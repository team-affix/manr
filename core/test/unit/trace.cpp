#include <cstdint>
#include <stdexcept>
#include <utility>
#include <vector>
#include <gtest/gtest.h>
#include "infrastructure/trace.hpp"

namespace {

struct TraceTest : public ::testing::Test {
    trace sut;

    std::vector<record> make_records() {
        std::vector<record> records;
        records.push_back(record{.outputs = bit_column::pack({true, false, true}), .steps = 3, .evaluations = {}});
        records.push_back(record{.outputs = bit_column::pack({false, false, true}), .steps = 5, .evaluations = {}});
        return records;
    }
};

}

TEST_F(TraceTest, ANewTraceHasNoBudget) {
    EXPECT_EQ(sut.get_budget(), 0u);
}

TEST_F(TraceTest, ANewTraceHasNoRecords) {
    EXPECT_TRUE(sut.get_records().empty());
}

TEST_F(TraceTest, ASetBudgetIsGot) {
    sut.set_budget(40);
    EXPECT_EQ(sut.get_budget(), 40u);
}

TEST_F(TraceTest, SettingTheBudgetAgainReplacesIt) {
    sut.set_budget(40);
    sut.set_budget(7);
    EXPECT_EQ(sut.get_budget(), 7u);
}

TEST_F(TraceTest, SetRecordsAreGotInOrder) {
    sut.set_records(make_records(), {4, 6});
    ASSERT_EQ(sut.get_records().size(), 2u);
    EXPECT_EQ(sut.get_records()[0].outputs, bit_column::pack({true, false, true}));
    EXPECT_EQ(sut.get_records()[0].steps, 3u);
    EXPECT_EQ(sut.get_records()[1].outputs, bit_column::pack({false, false, true}));
    EXPECT_EQ(sut.get_records()[1].steps, 5u);
}

TEST_F(TraceTest, SettingTheRecordsAgainReplacesThem) {
    sut.set_records(make_records(), {4, 6});
    std::vector<record> replacing;
    replacing.push_back(record{.outputs = bit_column::pack({false, true}), .steps = 1, .evaluations = {}});
    sut.set_records(std::move(replacing), {2});
    ASSERT_EQ(sut.get_records().size(), 1u);
    EXPECT_EQ(sut.get_records()[0].outputs, bit_column::pack({false, true}));
    EXPECT_EQ(sut.get_records()[0].steps, 1u);
}

TEST_F(TraceTest, TheRecordsGotAreTheStoredOnesAndCanBeChanged) {
    sut.set_records(make_records(), {4, 6});
    sut.get_records()[1].steps = 11;
    sut.get_records()[1].outputs.words[0] |= uint64_t{1} << 1;
    EXPECT_EQ(sut.get_records()[1].steps, 11u);
    EXPECT_EQ(sut.get_records()[1].outputs, bit_column::pack({false, true, true}));
}

TEST_F(TraceTest, ARecordOfManyRowsIsKeptWithOneStepTotalForThemAll) {
    std::vector<record> one;
    one.push_back(record{.outputs = bit_column::pack({true, false, false, true}), .steps = 2, .evaluations = {}});
    sut.set_records(std::move(one), {8});
    ASSERT_EQ(sut.get_records().size(), 1u);
    EXPECT_EQ(sut.get_records()[0].outputs, bit_column::pack({true, false, false, true}));
    EXPECT_EQ(sut.get_steps(sut.get_records()[0]), 8u);
}

TEST_F(TraceTest, TheBudgetAndTheRecordsAreIndependent) {
    sut.set_records(make_records(), {4, 6});
    sut.set_budget(12);
    EXPECT_EQ(sut.get_records().size(), 2u);
    EXPECT_EQ(sut.get_budget(), 12u);
}

TEST_F(TraceTest, SetRecordsKeepEachRecordsSteps) {
    sut.set_records(make_records(), {4, 6});
    EXPECT_EQ(sut.get_steps(sut.get_records()[0]), 4u);
    EXPECT_EQ(sut.get_steps(sut.get_records()[1]), 6u);
}

TEST_F(TraceTest, SettingTheRecordsAgainReplacesTheirSteps) {
    sut.set_records(make_records(), {4, 6});
    std::vector<record> replacing;
    replacing.push_back(record{.outputs = bit_column::pack({false, true}), .steps = 1, .evaluations = {}});
    sut.set_records(std::move(replacing), {9});
    EXPECT_EQ(sut.get_steps(sut.get_records()[0]), 9u);
}

TEST_F(TraceTest, SetStepsAreGotForThatRecordAlone) {
    sut.set_records(make_records(), {4, 6});
    sut.set_steps(sut.get_records()[1], 13);
    EXPECT_EQ(sut.get_steps(sut.get_records()[0]), 4u);
    EXPECT_EQ(sut.get_steps(sut.get_records()[1]), 13u);
}

TEST_F(TraceTest, SettingRecordsWithoutOneStepTotalEachThrowsInDebug) {
    EXPECT_THROW(sut.set_records(make_records(), {4}), std::logic_error);
}

TEST_F(TraceTest, TheStepsOfARecordNotInTheTraceThrowInDebug) {
    sut.set_records(make_records(), {4, 6});
    const record outside{.outputs = bit_column::pack({false}), .steps = 0, .evaluations = {}};
    EXPECT_THROW(sut.get_steps(outside), std::logic_error);
}
