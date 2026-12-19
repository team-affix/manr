#include <map>
#include <memory>
#include <set>
#include <utility>
#include <vector>
#include <gtest/gtest.h>
#include "infrastructure/record_replacer.hpp"

namespace {

// An evaluation of three rows and two arguments, by column (0 1 1) and (1 0 1), with a record for nodes 1 to 5; node
// N's column is listed in `node_columns` and it took N steps on each row. The call's record gives (0 1 0).
// Node 3's record owns an evaluation, so 3 is the evaluation's one owner. The cut is 3 over 2 (interior 3, 1), its
// syntax replaced by call node 100 and, when it reads them, param nodes 101 and 102.
struct RecordReplacerTest : public ::testing::Test {
    record_replacer sut;
    std::map<node_id, bit_column> node_columns{{1, bit_column::pack({true, false, false})},
                                               {2, bit_column::pack({false, true, true})},
                                               {3, bit_column::pack({true, true, false})},
                                               {4, bit_column::pack({false, false, true})},
                                               {5, bit_column::pack({true, false, true})}};
    evaluation replaced{.expression = nullptr,
                        .arguments = columns{.row_count = 3, .bits = {bit_column::pack({false, true, true}),
                                                                      bit_column::pack({true, false, true})}},
                        .records = {},
                        .owners = {}};
    cut_region region{.interior = {3, 1}, .edges = {2}, .reads_arguments = true};
    evaluation* owned_by_three = nullptr;

    void SetUp() override {
        for (const auto& [id, column] : node_columns)
            replaced.records.emplace(id, record{.outputs = column, .steps = id, .evaluations = {}});
        replaced.records.at(3).evaluations.push_back(make_evaluation());
        owned_by_three = replaced.records.at(3).evaluations[0].get();
        replaced.owners.insert(3);
    }
    static std::unique_ptr<evaluation> make_evaluation() {
        return std::make_unique<evaluation>(evaluation{
            .expression = nullptr, .arguments = columns{.row_count = 3, .bits = {}}, .records = {}, .owners = {}});
    }
    static record make_call_record() { return record{.outputs = bit_column::pack({false, true, false}), .steps = 1,
                                                     .evaluations = {}}; }
};

}

TEST_F(RecordReplacerTest, TheInteriorsRecordsAreTakenOutAndReturnedInTheInteriorsOrder) {
    const std::vector<record> taken = sut.replace_records(
        replaced, region, cut_call{.call_node = 100, .param_nodes = {101, 102}}, make_call_record());
    ASSERT_EQ(taken.size(), 2u);
    EXPECT_EQ(taken[0].outputs, node_columns.at(3));
    EXPECT_EQ(taken[0].steps, 3u);
    EXPECT_EQ(taken[1].outputs, node_columns.at(1));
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

TEST_F(RecordReplacerTest, TheCallNodeGetsTheCallsRecordWithItsWholeColumn) {
    record call_record = make_call_record();
    call_record.evaluations.push_back(make_evaluation());
    evaluation* const owned_by_call = call_record.evaluations[0].get();
    sut.replace_records(replaced, region, cut_call{.call_node = 100, .param_nodes = {101, 102}},
                        std::move(call_record));
    const record& placed = replaced.records.at(100);
    EXPECT_EQ(placed.outputs, bit_column::pack({false, true, false}));
    EXPECT_EQ(placed.steps, 1u);
    ASSERT_EQ(placed.evaluations.size(), 1u);
    EXPECT_EQ(placed.evaluations[0].get(), owned_by_call);
}

TEST_F(RecordReplacerTest, EachNewParamNodeGetsItsArgumentsWholeColumnAndNoSteps) {
    sut.replace_records(replaced, region, cut_call{.call_node = 100, .param_nodes = {101, 102}},
                        make_call_record());
    EXPECT_EQ(replaced.records.at(101).outputs, bit_column::pack({false, true, true}));
    EXPECT_EQ(replaced.records.at(101).steps, 0u);
    EXPECT_TRUE(replaced.records.at(101).evaluations.empty());
    EXPECT_EQ(replaced.records.at(102).outputs, bit_column::pack({true, false, true}));
    EXPECT_EQ(replaced.records.at(102).steps, 0u);
    EXPECT_TRUE(replaced.records.at(102).evaluations.empty());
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
    for (const node_id outside : {2, 4, 5}) {
        EXPECT_EQ(replaced.records.at(outside).outputs, node_columns.at(outside));
        EXPECT_EQ(replaced.records.at(outside).steps, outside);
    }
    EXPECT_EQ(replaced.records.size(), 6u);
}

TEST_F(RecordReplacerTest, AnInteriorOwnerIsNoLongerAnOwnerAndACallOwningNoEvaluationIsNone) {
    sut.replace_records(replaced, region, cut_call{.call_node = 100, .param_nodes = {101, 102}},
                        make_call_record());
    EXPECT_TRUE(replaced.owners.empty());
}

TEST_F(RecordReplacerTest, ACallRecordOwningAnEvaluationMakesTheCallNodeAnOwner) {
    record call_record = make_call_record();
    call_record.evaluations.push_back(make_evaluation());
    sut.replace_records(replaced, region, cut_call{.call_node = 100, .param_nodes = {101, 102}},
                        std::move(call_record));
    EXPECT_EQ(replaced.owners, (std::set<node_id>{100}));
}

TEST_F(RecordReplacerTest, AnOwnerOutsideTheInteriorStaysAnOwner) {
    replaced.records.at(5).evaluations.push_back(make_evaluation());
    replaced.owners.insert(5);
    sut.replace_records(replaced, region, cut_call{.call_node = 100, .param_nodes = {101, 102}},
                        make_call_record());
    EXPECT_EQ(replaced.owners, (std::set<node_id>{5}));
}
