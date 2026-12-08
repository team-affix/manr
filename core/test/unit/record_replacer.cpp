#include <any>
#include <memory>
#include <utility>
#include <vector>
#include <gtest/gtest.h>
#include "infrastructure/record_replacer.hpp"

namespace {

// An evaluation of two arguments, 7 and 8, with a record for nodes 1 to 5; node N's output is N and it took N steps.
// Node 3's record owns an evaluation. The cut is 3 over 2 (interior 3, 1), its syntax replaced by call node 100
// and, when it reads them, param nodes 101 and 102.
struct RecordReplacerTest : public ::testing::Test {
    record_replacer sut;
    evaluation replaced{.expression = nullptr, .arguments = {std::any(7), std::any(8)}, .records = {}};
    cut_region region{.interior = {3, 1}, .edges = {2}, .reads_arguments = true};
    evaluation* owned_by_three = nullptr;

    void SetUp() override {
        for (const node_id id : {1, 2, 3, 4, 5})
            replaced.records.emplace(id, record{.output = std::any(static_cast<int>(id)), .steps = id,
                                                .evaluations = {}});
        replaced.records.at(3).evaluations.push_back(
            std::make_unique<evaluation>(evaluation{.expression = nullptr, .arguments = {}, .records = {}}));
        owned_by_three = replaced.records.at(3).evaluations[0].get();
    }
    static record make_call_record() { return record{.output = std::any(42), .steps = 1, .evaluations = {}}; }
};

}

TEST_F(RecordReplacerTest, TheInteriorsRecordsAreTakenOutAndReturnedInTheInteriorsOrder) {
    const std::vector<record> taken = sut.replace_records(
        replaced, region, cut_call{.call_node = 100, .param_nodes = {101, 102}}, make_call_record());
    ASSERT_EQ(taken.size(), 2u);
    EXPECT_EQ(std::any_cast<int>(taken[0].output), 3);
    EXPECT_EQ(taken[0].steps, 3u);
    EXPECT_EQ(std::any_cast<int>(taken[1].output), 1);
    EXPECT_FALSE(replaced.records.contains(3));
    EXPECT_FALSE(replaced.records.contains(1));
}

TEST_F(RecordReplacerTest, ATakenRecordKeepsTheEvaluationsItOwns) {
    const std::vector<record> taken = sut.replace_records(
        replaced, region, cut_call{.call_node = 100, .param_nodes = {101, 102}}, make_call_record());
    ASSERT_EQ(taken[0].evaluations.size(), 1u);
    EXPECT_EQ(taken[0].evaluations[0].get(), owned_by_three);
}

TEST_F(RecordReplacerTest, TheCallNodeGetsTheCallsRecord) {
    record call_record = make_call_record();
    call_record.evaluations.push_back(
        std::make_unique<evaluation>(evaluation{.expression = nullptr, .arguments = {}, .records = {}}));
    evaluation* const owned_by_call = call_record.evaluations[0].get();
    sut.replace_records(replaced, region, cut_call{.call_node = 100, .param_nodes = {101, 102}},
                        std::move(call_record));
    const record& placed = replaced.records.at(100);
    EXPECT_EQ(std::any_cast<int>(placed.output), 42);
    EXPECT_EQ(placed.steps, 1u);
    ASSERT_EQ(placed.evaluations.size(), 1u);
    EXPECT_EQ(placed.evaluations[0].get(), owned_by_call);
}

TEST_F(RecordReplacerTest, EachNewParamNodeGetsItsArgumentAndNoSteps) {
    sut.replace_records(replaced, region, cut_call{.call_node = 100, .param_nodes = {101, 102}},
                        make_call_record());
    EXPECT_EQ(std::any_cast<int>(replaced.records.at(101).output), 7);
    EXPECT_EQ(replaced.records.at(101).steps, 0u);
    EXPECT_TRUE(replaced.records.at(101).evaluations.empty());
    EXPECT_EQ(std::any_cast<int>(replaced.records.at(102).output), 8);
    EXPECT_EQ(replaced.records.at(102).steps, 0u);
}

TEST_F(RecordReplacerTest, ACallWithoutParamNodesAddsOnlyTheCallsRecord) {
    region = cut_region{.interior = {3}, .edges = {1, 2}, .reads_arguments = false};
    sut.replace_records(replaced, region, cut_call{.call_node = 100, .param_nodes = {}}, make_call_record());
    EXPECT_EQ(replaced.records.size(), 5u);
    EXPECT_TRUE(replaced.records.contains(100));
}

TEST_F(RecordReplacerTest, RecordsOutsideTheInteriorAreLeftAsTheyWere) {
    sut.replace_records(replaced, region, cut_call{.call_node = 100, .param_nodes = {101, 102}},
                        make_call_record());
    EXPECT_EQ(std::any_cast<int>(replaced.records.at(2).output), 2);
    EXPECT_EQ(replaced.records.at(4).steps, 4u);
    EXPECT_EQ(std::any_cast<int>(replaced.records.at(5).output), 5);
    EXPECT_EQ(replaced.records.size(), 6u);
}
