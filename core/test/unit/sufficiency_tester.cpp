#include <algorithm>
#include <cstddef>
#include <map>
#include <memory>
#include <random>
#include <utility>
#include <vector>
#include <gmock/gmock.h>
#include <gtest/gtest.h>
#include "infrastructure/bit_reader.hpp"
#include "infrastructure/sufficiency_tester.hpp"

namespace {

using ::testing::_;
using ::testing::NiceMock;

struct MockReadBit {
    MOCK_METHOD(bool, read_bit, (const bit_column&, size_t), (const));
};

using bits_t = std::vector<bool>;
using node_bits_t = std::vector<std::pair<node_id, bits_t>>;

// Each row of the cut is one evaluation, made by `add_row` with its nodes' records, its arguments and what the cut
// gave on it. The bit reader reads each bit for real.
struct SufficiencyTesterTest : public ::testing::Test {
    NiceMock<MockReadBit> read_bit;
    sufficiency_tester<NiceMock<MockReadBit>> sut{read_bit};

    std::vector<std::unique_ptr<evaluation>> evaluations;
    std::vector<node_id> candidates;
    std::vector<node_id> current;
    std::vector<cut_row> rows;
    wire_request request{.candidates = &candidates, .current = &current, .rows = &rows, .reads_arguments = false};

    void SetUp() override {
        ON_CALL(read_bit, read_bit(_, _)).WillByDefault([](const bit_column& column, size_t row) {
            const bit_reader reader;
            return reader.read_bit(column, row);
        });
    }
    void add_row(const node_bits_t& records, const std::vector<bits_t>& arguments, const bits_t& output) {
        std::vector<bit_column> argument_bits;
        for (const bits_t& argument : arguments) argument_bits.push_back(bit_column::pack(argument));
        evaluations.push_back(std::make_unique<evaluation>(
            evaluation{.expression = nullptr,
                       .arguments = columns{.row_count = output.size(), .bits = argument_bits},
                       .records = {},
                       .owners = {}}));
        for (const auto& [id, bits] : records)
            evaluations.back()->records.emplace(
                id, record{.outputs = bit_column::pack(bits), .steps = 0, .evaluations = {}});
        rows.push_back(cut_row{.evaluation = evaluations.back().get(),
                               .trace_record = nullptr,
                               .seen = example_columns{.inputs = columns{.row_count = output.size(), .bits = {}},
                                                       .output = bit_column::pack(output)},
                               .interior_steps = 0});
    }
    static bits_t make_bits(size_t row_count, size_t from, size_t to) {
        bits_t bits(row_count, false);
        for (size_t row = from; row < to; ++row) bits[row] = true;
        return bits;
    }
};

}

TEST_F(SufficiencyTesterTest, AWireThatIsTheOutputSuffices) {
    add_row({{4, {true, false, true}}}, {}, {true, false, true});
    EXPECT_TRUE(sut.test_sufficiency(request, {4}));
}

TEST_F(SufficiencyTesterTest, AWireThatIsTheOutputNegatedSuffices) {
    add_row({{4, {true, false, true}}}, {}, {false, true, false});
    EXPECT_TRUE(sut.test_sufficiency(request, {4}));
}

TEST_F(SufficiencyTesterTest, AWireTwoRowsAgreeOnWhileTheOutputDiffersDoesNotSuffice) {
    add_row({{4, {true, true, false}}}, {}, {true, false, false});
    EXPECT_FALSE(sut.test_sufficiency(request, {4}));
}

TEST_F(SufficiencyTesterTest, NeitherInputOfAnXorSufficesAloneButBothDo) {
    add_row({{4, {false, false, true, true}}, {5, {false, true, false, true}}}, {}, {false, true, true, false});
    EXPECT_FALSE(sut.test_sufficiency(request, {4}));
    EXPECT_FALSE(sut.test_sufficiency(request, {5}));
    EXPECT_TRUE(sut.test_sufficiency(request, {4, 5}));
    EXPECT_TRUE(sut.test_sufficiency(request, {5, 4}));
}

TEST_F(SufficiencyTesterTest, ANeedlessWireBesideSufficientOnesStillSuffices) {
    add_row({{4, {false, true, false, true}}, {5, {true, true, false, false}}}, {}, {false, true, false, true});
    EXPECT_TRUE(sut.test_sufficiency(request, {5, 4}));
}

TEST_F(SufficiencyTesterTest, AWireNamedTwiceIsReadAsOnce) {
    add_row({{4, {true, true, false}}}, {}, {true, false, false});
    EXPECT_FALSE(sut.test_sufficiency(request, {4, 4}));
}

TEST_F(SufficiencyTesterTest, NoWiresSufficeWhenTheOutputIsConstantlyTrue) {
    add_row({{4, {true, false, true}}}, {}, {true, true, true});
    EXPECT_TRUE(sut.test_sufficiency(request, {}));
}

TEST_F(SufficiencyTesterTest, NoWiresSufficeWhenTheOutputIsConstantlyFalse) {
    add_row({{4, {true, false, true}}}, {}, {false, false, false});
    EXPECT_TRUE(sut.test_sufficiency(request, {}));
}

TEST_F(SufficiencyTesterTest, NoWiresDoNotSufficeWhenTheOutputVaries) {
    add_row({{4, {true, false, true}}}, {}, {false, false, true});
    EXPECT_FALSE(sut.test_sufficiency(request, {}));
}

TEST_F(SufficiencyTesterTest, NoWiresDoNotSufficeWhenTheOutputVariesOnlyAcrossEvaluations) {
    add_row({}, {}, {true, true});
    add_row({}, {}, {false});
    EXPECT_FALSE(sut.test_sufficiency(request, {}));
}

TEST_F(SufficiencyTesterTest, AConstantWireSufficesOnlyWhereTheOutputIsConstant) {
    add_row({{4, {true, true}}}, {}, {false, false});
    EXPECT_TRUE(sut.test_sufficiency(request, {4}));
    rows.clear();
    add_row({{4, {true, true}}}, {}, {false, true});
    EXPECT_FALSE(sut.test_sufficiency(request, {4}));
}

TEST_F(SufficiencyTesterTest, ACutWithNoRowsIsServedByAnything) {
    EXPECT_TRUE(sut.test_sufficiency(request, {}));
    EXPECT_TRUE(sut.test_sufficiency(request, {4, 5}));
}

TEST_F(SufficiencyTesterTest, ASingleRowIsServedByNoWires) {
    add_row({{4, {true}}}, {}, {true});
    EXPECT_TRUE(sut.test_sufficiency(request, {}));
}

TEST_F(SufficiencyTesterTest, AConflictBetweenRowsOfDifferentEvaluationsIsFound) {
    add_row({{4, {true, false}}}, {}, {false, true});
    add_row({{4, {true}}}, {}, {true});
    EXPECT_FALSE(sut.test_sufficiency(request, {4}));
}

TEST_F(SufficiencyTesterTest, AConflictBetweenTheLastRowsOfTwoEvaluationsIsFound) {
    add_row({{4, {false, false, true}}}, {}, {false, false, true});
    add_row({{4, {false, true}}}, {}, {false, false});
    EXPECT_FALSE(sut.test_sufficiency(request, {4}));
}

TEST_F(SufficiencyTesterTest, RowsOfDifferentEvaluationsThatAgreeOnTheOutputSuffice) {
    add_row({{4, {true, false}}}, {}, {false, true});
    add_row({{4, {false, true, true}}}, {}, {true, false, false});
    add_row({{4, {false}}}, {}, {true});
    EXPECT_TRUE(sut.test_sufficiency(request, {4}));
}

TEST_F(SufficiencyTesterTest, EachRowsWireIsReadFromItsOwnEvaluation) {
    // Read from the first evaluation alone, both rows would be one group with two outputs.
    add_row({{4, {true}}}, {}, {true});
    add_row({{4, {false}}}, {}, {false});
    EXPECT_TRUE(sut.test_sufficiency(request, {4}));
}

TEST_F(SufficiencyTesterTest, AnEvaluationThatSawNoRowsChangesNothing) {
    add_row({{4, {true, false}}}, {}, {true, false});
    add_row({{4, {}}}, {}, {});
    add_row({{4, {false}}}, {}, {false});
    EXPECT_TRUE(sut.test_sufficiency(request, {4}));
    EXPECT_FALSE(sut.test_sufficiency(request, {}));
}

TEST_F(SufficiencyTesterTest, AnEvaluationThatSawNoRowsHidesNoConflictAfterIt) {
    add_row({{4, {true}}}, {}, {true});
    add_row({{4, {}}}, {}, {});
    add_row({{4, {true}}}, {}, {false});
    EXPECT_FALSE(sut.test_sufficiency(request, {4}));
}

TEST_F(SufficiencyTesterTest, TheArgumentsOfACutThatReadsThemAreReadWithTheWires) {
    request.reads_arguments = true;
    add_row({{4, {true, true, true, true}}}, {{false, true, false, true}, {false, false, true, true}},
            {false, true, true, false});
    EXPECT_TRUE(sut.test_sufficiency(request, {4}));
    EXPECT_TRUE(sut.test_sufficiency(request, {}));
}

TEST_F(SufficiencyTesterTest, TheArgumentsOfACutThatDoesNotReadThemAreIgnored) {
    request.reads_arguments = false;
    add_row({{4, {true, true, true, true}}}, {{false, true, false, true}, {false, false, true, true}},
            {false, true, true, false});
    EXPECT_FALSE(sut.test_sufficiency(request, {4}));
    EXPECT_FALSE(sut.test_sufficiency(request, {}));
}

TEST_F(SufficiencyTesterTest, ArgumentsThatDoNotTellTheRowsApartNeedTheWire) {
    request.reads_arguments = true;
    add_row({{4, {false, true}}}, {{true, true}}, {false, true});
    EXPECT_FALSE(sut.test_sufficiency(request, {}));
    EXPECT_TRUE(sut.test_sufficiency(request, {4}));
}

TEST_F(SufficiencyTesterTest, TheArgumentsAreReadFromEachRowsOwnEvaluation) {
    request.reads_arguments = true;
    add_row({}, {{true, false}}, {true, false});
    add_row({}, {{false}}, {false});
    add_row({}, {{true, true}}, {true, true});
    EXPECT_TRUE(sut.test_sufficiency(request, {}));
}

TEST_F(SufficiencyTesterTest, AConflictOnTheArgumentsAcrossEvaluationsIsFound) {
    request.reads_arguments = true;
    add_row({{4, {false, true}}}, {{true, false}}, {true, false});
    add_row({{4, {false}}}, {{true}}, {false});
    EXPECT_FALSE(sut.test_sufficiency(request, {4}));
}

TEST_F(SufficiencyTesterTest, AnExpressionWithNoArgumentsReadsNoneEvenWhenTheCutReadsThem) {
    request.reads_arguments = true;
    add_row({{4, {true, true}}}, {}, {true, false});
    EXPECT_FALSE(sut.test_sufficiency(request, {4}));
}

TEST_F(SufficiencyTesterTest, ARowPastTheFirstWordIsReadFromTheSecondWord) {
    // Only row 64 gives true; it is told apart only by its wire, set in the second word alone.
    add_row({{4, make_bits(70, 64, 65)}}, {}, make_bits(70, 64, 65));
    EXPECT_TRUE(sut.test_sufficiency(request, {4}));
    EXPECT_FALSE(sut.test_sufficiency(request, {}));
}

TEST_F(SufficiencyTesterTest, AConflictInTheThirdWordIsFound) {
    bits_t output = make_bits(130, 64, 130);
    output[129] = false;
    add_row({{4, make_bits(130, 64, 130)}}, {}, output);
    EXPECT_FALSE(sut.test_sufficiency(request, {4}));
}

TEST_F(SufficiencyTesterTest, WiresSplittingRowsAcrossWordsSuffice) {
    // The output is true on rows 60 to 69 and 128: wire 4 is set on 60 to 69, wire 5 on 128 alone.
    bits_t output = make_bits(130, 60, 70);
    output[128] = true;
    add_row({{4, make_bits(130, 60, 70)}, {5, make_bits(130, 128, 129)}}, {}, output);
    EXPECT_FALSE(sut.test_sufficiency(request, {4}));
    EXPECT_FALSE(sut.test_sufficiency(request, {5}));
    EXPECT_TRUE(sut.test_sufficiency(request, {4, 5}));
}

TEST_F(SufficiencyTesterTest, RowsOfALongEvaluationAreMatchedWithThoseOfAShortOneAfterIt) {
    add_row({{4, make_bits(100, 0, 100)}}, {}, make_bits(100, 0, 100));
    add_row({{4, {true, false}}}, {}, {false, false});
    EXPECT_FALSE(sut.test_sufficiency(request, {4}));
    rows.pop_back();
    add_row({{4, {true, false}}}, {}, {true, false});
    EXPECT_TRUE(sut.test_sufficiency(request, {4}));
}

TEST_F(SufficiencyTesterTest, ArgumentsPastTheFirstWordAreRead) {
    request.reads_arguments = true;
    add_row({}, {make_bits(80, 70, 71)}, make_bits(80, 70, 71));
    EXPECT_TRUE(sut.test_sufficiency(request, {}));
    request.reads_arguments = false;
    EXPECT_FALSE(sut.test_sufficiency(request, {}));
}

TEST_F(SufficiencyTesterTest, ItAgreesWithABruteForceReferenceOnManyRandomCuts) {
    std::mt19937 random(20261219);
    size_t sufficient = 0;
    size_t insufficient = 0;
    for (size_t trial = 0; trial < 1500; ++trial) {
        evaluations.clear();
        rows.clear();
        const size_t node_count = 1 + random() % 4;
        const size_t parameter_count = random() % 3;
        const size_t evaluation_count = 1 + random() % 3;
        request.reads_arguments = random() % 2 == 0;
        std::vector<node_id> wires;
        for (size_t node = 0; node < node_count; ++node)
            if (random() % 2 == 0) wires.push_back(10 + node);
        std::shuffle(wires.begin(), wires.end(), random);
        // The output is random, or a parity of some of what is read (wires, then arguments if read) so it suffices.
        const bool derived = random() % 2 == 0;
        std::vector<bool> in_parity(wires.size() + (request.reads_arguments ? parameter_count : 0));
        for (size_t place = 0; place < in_parity.size(); ++place) in_parity[place] = random() % 2 == 0;
        std::map<std::vector<bool>, bool> reference;
        bool expected = true;
        for (size_t made = 0; made < evaluation_count; ++made) {
            const size_t choice = random() % 10;
            const size_t row_count = choice == 0 ? 0 : choice == 1 ? 60 + random() % 80 : 1 + random() % 6;
            node_bits_t records;
            for (size_t node = 0; node < node_count; ++node) {
                bits_t bits(row_count);
                for (size_t row = 0; row < row_count; ++row) bits[row] = random() % 2 == 0;
                records.emplace_back(10 + node, bits);
            }
            std::vector<bits_t> arguments(parameter_count, bits_t(row_count));
            for (bits_t& argument : arguments)
                for (size_t row = 0; row < row_count; ++row) argument[row] = random() % 2 == 0;
            bits_t output(row_count);
            for (size_t row = 0; row < row_count; ++row) {
                std::vector<bool> key;
                for (const node_id wire : wires) key.push_back(records[wire - 10].second[row]);
                if (request.reads_arguments)
                    for (const bits_t& argument : arguments) key.push_back(argument[row]);
                bool parity = false;
                for (size_t place = 0; place < key.size(); ++place) parity = parity != (in_parity[place] && key[place]);
                output[row] = derived ? parity : random() % 2 == 0;
                const auto [found, inserted] = reference.emplace(key, output[row]);
                if (!inserted && found->second != output[row]) expected = false;
            }
            add_row(records, arguments, output);
        }
        ++(expected ? sufficient : insufficient);
        ASSERT_EQ(sut.test_sufficiency(request, wires), expected) << "trial " << trial;
    }
    EXPECT_GT(sufficient, 300u);
    EXPECT_GT(insufficient, 300u);
}
