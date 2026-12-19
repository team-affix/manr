#include <algorithm>
#include <cstddef>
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
