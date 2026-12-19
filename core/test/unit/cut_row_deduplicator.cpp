#include <algorithm>
#include <cstddef>
#include <random>
#include <vector>
#include <gmock/gmock.h>
#include <gtest/gtest.h>
#include "infrastructure/bit_reader.hpp"
#include "infrastructure/cut_row_deduplicator.hpp"
#include "value_objects/bit_column.hpp"

namespace {

using ::testing::_;
using ::testing::NiceMock;

struct MockReadBit {
    MOCK_METHOD(bool, read_bit, (const bit_column&, size_t), (const));
};

struct StrictMockReadBitHolder {
    ::testing::StrictMock<MockReadBit> read_bit;
};

// Two evaluations of a cut over two inputs: the first sees (1 0), (0 1), (1 0) giving 1, 0, 1; the second sees (0 1),
// (1 1) giving 0, 1. The bit reader reads each bit for real.
struct CutRowDeduplicatorTest : public ::testing::Test {
    NiceMock<MockReadBit> read_bit;
    cut_row_deduplicator<NiceMock<MockReadBit>> sut{read_bit};
    std::vector<cut_row> rows{make_row({true, false, true}, {false, true, false}, {true, false, true}),
                              make_row({false, true}, {true, true}, {false, true})};

    static cut_row make_row(std::vector<bool> first, std::vector<bool> second, std::vector<bool> output) {
        const size_t row_count = output.size();
        return cut_row{.evaluation = nullptr,
                       .trace_record = nullptr,
                       .seen = example_columns{.inputs = columns{.row_count = row_count,
                                                                 .bits = {bit_column::pack(first),
                                                                          bit_column::pack(second)}},
                                               .output = bit_column::pack(output)},
                       .interior_steps = 1};
    }

    CutRowDeduplicatorTest() {
        ON_CALL(read_bit, read_bit(_, _)).WillByDefault([](const bit_column& column, size_t row) {
            return ((column.words[row / 64] >> (row % 64)) & 1) == 1;
        });
    }
};

}

TEST_F(CutRowDeduplicatorTest, EachDistinctInputIsReadOnceInTheOrderItIsFirstSeenAcrossTheEvaluations) {
    EXPECT_EQ(sut.deduplicate_rows(rows), (std::vector<example>{example{.inputs = {true, false}, .output = true},
                                                                 example{.inputs = {false, true}, .output = false},
                                                                 example{.inputs = {true, true}, .output = true}}));
}

TEST_F(CutRowDeduplicatorTest, ARepeatKeepsTheFirstOutputSeen) {
    rows[1] = make_row({true}, {false}, {false});
    EXPECT_EQ(sut.deduplicate_rows(rows), (std::vector<example>{example{.inputs = {true, false}, .output = true},
                                                                 example{.inputs = {false, true}, .output = false}}));
}

TEST_F(CutRowDeduplicatorTest, NoRowsReadNoExamples) {
    EXPECT_TRUE(sut.deduplicate_rows({}).empty());
    EXPECT_TRUE(sut.deduplicate_rows({make_row({}, {}, {})}).empty());
}

TEST_F(CutRowDeduplicatorTest, ACutWithNoInputsReadsOneExample) {
    const cut_row constant{.evaluation = nullptr,
                           .trace_record = nullptr,
                           .seen = example_columns{.inputs = columns{.row_count = 3, .bits = {}},
                                                   .output = bit_column::pack({true, true, true})},
                           .interior_steps = 1};
    EXPECT_EQ(sut.deduplicate_rows({constant, constant}),
              (std::vector<example>{example{.inputs = {}, .output = true}}));
}

TEST_F(CutRowDeduplicatorTest, ItReadsWhatTransposingEveryRowThenDroppingRepeatsWould) {
    std::vector<example> expected;
    std::vector<std::vector<bool>> seen;
    const bit_reader reader;
    for (const cut_row& row : rows)
        for (size_t data_row = 0; data_row < row.seen.inputs.row_count; ++data_row) {
            const std::vector<bool> inputs{reader.read_bit(row.seen.inputs.bits[0], data_row),
                                           reader.read_bit(row.seen.inputs.bits[1], data_row)};
            if (std::find(seen.begin(), seen.end(), inputs) != seen.end()) continue;
            seen.push_back(inputs);
            expected.push_back(example{.inputs = inputs, .output = reader.read_bit(row.seen.output, data_row)});
        }
    EXPECT_EQ(sut.deduplicate_rows(rows), expected);
}

namespace {

// The reference: every row transposed one bit at a time, kept when its inputs were not seen before.
struct CutRowDeduplicatorReferenceTest : public CutRowDeduplicatorTest {
    static std::vector<example> deduplicate_by_reference(const std::vector<cut_row>& deduplicated) {
        const bit_reader reader;
        std::vector<example> expected;
        std::vector<std::vector<bool>> seen;
        for (const cut_row& row : deduplicated)
            for (size_t data_row = 0; data_row < row.seen.inputs.row_count; ++data_row) {
                std::vector<bool> inputs;
                for (const bit_column& column : row.seen.inputs.bits)
                    inputs.push_back(reader.read_bit(column, data_row));
                if (std::find(seen.begin(), seen.end(), inputs) != seen.end()) continue;
                seen.push_back(inputs);
                expected.push_back(example{.inputs = inputs, .output = reader.read_bit(row.seen.output, data_row)});
            }
        return expected;
    }

    // `row_count` rows over `input_count` inputs, each input true at the given chance in a thousand; few inputs or a
    // low chance make repeats common.
    static cut_row draw_row(size_t input_count, size_t row_count, size_t permille, std::mt19937_64& random) {
        columns inputs{.row_count = row_count, .bits = {}};
        for (size_t input = 0; input < input_count; ++input) {
            std::vector<bool> bits(row_count);
            for (size_t row = 0; row < row_count; ++row) bits[row] = random() % 1000 < permille;
            inputs.bits.push_back(bit_column::pack(bits));
        }
        std::vector<bool> output(row_count);
        for (size_t row = 0; row < row_count; ++row) output[row] = (random() & 1) == 1;
        return cut_row{.evaluation = nullptr,
                       .trace_record = nullptr,
                       .seen = example_columns{.inputs = inputs, .output = bit_column::pack(output)},
                       .interior_steps = 1};
    }
};

}

TEST_F(CutRowDeduplicatorReferenceTest, ReadsWhatTheReferenceReadsOnManyRandomCutsOfEveryWidthAroundAWord) {
    std::mt19937_64 random(17);
    for (size_t trial = 0; trial < 400; ++trial) {
        const std::vector<size_t> widths{0, 1, 2, 3, 5, 8, 63, 64, 65, 127, 128, 129, 140};
        const size_t input_count = widths[random() % widths.size()];
        const size_t permille = std::vector<size_t>{0, 20, 500, 980, 1000}[random() % 5];
        std::vector<cut_row> drawn;
        const size_t evaluation_count = random() % 4;
        for (size_t evaluation = 0; evaluation < evaluation_count; ++evaluation)
            drawn.push_back(draw_row(input_count, random() % 200, permille, random));
        EXPECT_EQ(sut.deduplicate_rows(drawn), deduplicate_by_reference(drawn))
            << "trial " << trial << " inputs " << input_count << " permille " << permille;
    }
}

TEST_F(CutRowDeduplicatorReferenceTest, KeepsTwoInputsThatDifferOnlyPastTheFirstWordOfSixtyFour) {
    std::vector<bool> low(66, false);
    std::vector<bool> high(66, false);
    high[65] = true;
    std::vector<example> wanted{example{.inputs = low, .output = false}, example{.inputs = high, .output = true}};
    columns inputs{.row_count = 3, .bits = {}};
    for (size_t input = 0; input < 66; ++input)
        inputs.bits.push_back(bit_column::pack({false, input == 65, false}));
    const cut_row row{.evaluation = nullptr,
                      .trace_record = nullptr,
                      .seen = example_columns{.inputs = inputs, .output = bit_column::pack({false, true, true})},
                      .interior_steps = 1};
    EXPECT_EQ(sut.deduplicate_rows({row}), wanted);
}

TEST_F(CutRowDeduplicatorReferenceTest, FindsARepeatOfARowFromAnEarlierEvaluationPastTheFirstWordOfRows) {
    std::vector<bool> first(70, false);
    std::vector<bool> second(70, true);
    first[69] = true;
    second[69] = false;
    const cut_row later = make_row(first, second, std::vector<bool>(70, false));
    const cut_row earlier = make_row({true}, {false}, {true});
    const std::vector<example> read = sut.deduplicate_rows({earlier, later});
    EXPECT_EQ(read, (std::vector<example>{example{.inputs = {true, false}, .output = true},
                                          example{.inputs = {false, true}, .output = false}}));
}

TEST_F(CutRowDeduplicatorReferenceTest, ReadsTheOutputBitOfEveryRowItKeepsAndOfNoOther) {
    StrictMockReadBitHolder holder;
    cut_row_deduplicator<::testing::StrictMock<MockReadBit>> strict{holder.read_bit};
    {
        ::testing::InSequence in_order;
        EXPECT_CALL(holder.read_bit, read_bit(rows[0].seen.output, 0)).WillOnce(::testing::Return(true));
        EXPECT_CALL(holder.read_bit, read_bit(rows[0].seen.output, 1)).WillOnce(::testing::Return(false));
        EXPECT_CALL(holder.read_bit, read_bit(rows[1].seen.output, 1)).WillOnce(::testing::Return(true));
    }
    EXPECT_EQ(strict.deduplicate_rows(rows).size(), 3u);
}
