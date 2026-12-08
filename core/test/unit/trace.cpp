#include <any>
#include <utility>
#include <vector>
#include <gtest/gtest.h>
#include "infrastructure/trace.hpp"

namespace {

struct TraceTest : public ::testing::Test {
    trace sut;

    std::vector<record> make_records() {
        std::vector<record> records;
        records.push_back(record{.output = std::any(1), .steps = 3, .evaluations = {}});
        records.push_back(record{.output = std::any(2), .steps = 5, .evaluations = {}});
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
    sut.set_records(make_records());
    ASSERT_EQ(sut.get_records().size(), 2u);
    EXPECT_EQ(std::any_cast<int>(sut.get_records()[0].output), 1);
    EXPECT_EQ(sut.get_records()[0].steps, 3u);
    EXPECT_EQ(std::any_cast<int>(sut.get_records()[1].output), 2);
    EXPECT_EQ(sut.get_records()[1].steps, 5u);
}

TEST_F(TraceTest, SettingTheRecordsAgainReplacesThem) {
    sut.set_records(make_records());
    std::vector<record> replacing;
    replacing.push_back(record{.output = std::any(9), .steps = 1, .evaluations = {}});
    sut.set_records(std::move(replacing));
    ASSERT_EQ(sut.get_records().size(), 1u);
    EXPECT_EQ(std::any_cast<int>(sut.get_records()[0].output), 9);
}

TEST_F(TraceTest, TheRecordsGotAreTheStoredOnesAndCanBeChanged) {
    sut.set_records(make_records());
    sut.get_records()[1].steps = 11;
    EXPECT_EQ(sut.get_records()[1].steps, 11u);
}

TEST_F(TraceTest, TheBudgetAndTheRecordsAreIndependent) {
    sut.set_records(make_records());
    sut.set_budget(12);
    EXPECT_EQ(sut.get_records().size(), 2u);
    EXPECT_EQ(sut.get_budget(), 12u);
}
