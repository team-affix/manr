#include <memory>
#include <set>
#include <utility>
#include <vector>
#include <gtest/gtest.h>
#include "infrastructure/record_replacer.hpp"

namespace {

// An evaluation of two arguments, false and true, with a record for nodes 1 to 5; node N's output is whether N is odd
// and it took N steps. The call's record gives false.
// Node 3's record owns an evaluation, so 3 is the evaluation's one owner. The cut is 3 over 2 (interior 3, 1), its syntax replaced by call node 100
// and, when it reads them, param nodes 101 and 102.
struct RecordReplacerTest : public ::testing::Test {
    record_replacer sut;
    evaluation replaced{.expression = nullptr, .arguments = {false, true}, .records = {}, .owners = {}};
    cut_region region{.interior = {3, 1}, .edges = {2}, .reads_arguments = true};
    evaluation* owned_by_three = nullptr;

    void SetUp() override {
        for (const node_id id : {1, 2, 3, 4, 5})
            replaced.records.emplace(id, record{.output = id % 2 == 1, .steps = id,
                                                .evaluations = {}});
        replaced.records.at(3).evaluations.push_back(
            std::make_unique<evaluation>(evaluation{.expression = nullptr, .arguments = {}, .records = {}, .owners = {}}));
        owned_by_three = replaced.records.at(3).evaluations[0].get();
        replaced.owners.insert(3);
    }
    static record make_call_record() { return record{.output = false, .steps = 1, .evaluations = {}}; }
};

}

TEST_F(RecordReplacerTest, TheInteriorsRecordsAreTakenOutAndReturnedInTheInteriorsOrder) {
    const std::vector<record> taken = sut.replace_records(
        replaced, region, cut_call{.call_node = 100, .param_nodes = {101, 102}}, make_call_record());
    ASSERT_EQ(taken.size(), 2u);
    EXPECT_TRUE(taken[0].output);
    EXPECT_EQ(taken[0].steps, 3u);
    EXPECT_TRUE(taken[1].output);
    EXPECT_EQ(taken[1].steps, 1u);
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
        std::make_unique<evaluation>(evaluation{.expression = nullptr, .arguments = {}, .records = {}, .owners = {}}));
    evaluation* const owned_by_call = call_record.evaluations[0].get();
    sut.replace_records(replaced, region, cut_call{.call_node = 100, .param_nodes = {101, 102}},
                        std::move(call_record));
    const record& placed = replaced.records.at(100);
    EXPECT_FALSE(placed.output);
    EXPECT_EQ(placed.steps, 1u);
    ASSERT_EQ(placed.evaluations.size(), 1u);
    EXPECT_EQ(placed.evaluations[0].get(), owned_by_call);
}

TEST_F(RecordReplacerTest, EachNewParamNodeGetsItsArgumentAndNoSteps) {
    sut.replace_records(replaced, region, cut_call{.call_node = 100, .param_nodes = {101, 102}},
                        make_call_record());
    EXPECT_FALSE(replaced.records.at(101).output);
    EXPECT_EQ(replaced.records.at(101).steps, 0u);
    EXPECT_TRUE(replaced.records.at(101).evaluations.empty());
    EXPECT_TRUE(replaced.records.at(102).output);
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
    EXPECT_FALSE(replaced.records.at(2).output);
    EXPECT_EQ(replaced.records.at(2).steps, 2u);
    EXPECT_EQ(replaced.records.at(4).steps, 4u);
    EXPECT_TRUE(replaced.records.at(5).output);
    EXPECT_EQ(replaced.records.at(5).steps, 5u);
    EXPECT_EQ(replaced.records.size(), 6u);
}

TEST_F(RecordReplacerTest, AnInteriorOwnerIsNoLongerAnOwnerAndACallOwningNoEvaluationIsNone) {
    sut.replace_records(replaced, region, cut_call{.call_node = 100, .param_nodes = {101, 102}},
                        make_call_record());
    EXPECT_TRUE(replaced.owners.empty());
}

TEST_F(RecordReplacerTest, ACallRecordOwningAnEvaluationMakesTheCallNodeAnOwner) {
    record call_record = make_call_record();
    call_record.evaluations.push_back(
        std::make_unique<evaluation>(evaluation{.expression = nullptr, .arguments = {}, .records = {}, .owners = {}}));
    sut.replace_records(replaced, region, cut_call{.call_node = 100, .param_nodes = {101, 102}},
                        std::move(call_record));
    EXPECT_EQ(replaced.owners, (std::set<node_id>{100}));
}

TEST_F(RecordReplacerTest, AnOwnerOutsideTheInteriorStaysAnOwner) {
    replaced.records.at(5).evaluations.push_back(
        std::make_unique<evaluation>(evaluation{.expression = nullptr, .arguments = {}, .records = {}, .owners = {}}));
    replaced.owners.insert(5);
    sut.replace_records(replaced, region, cut_call{.call_node = 100, .param_nodes = {101, 102}},
                        make_call_record());
    EXPECT_EQ(replaced.owners, (std::set<node_id>{5}));
}
