#include <memory>
#include <set>
#include <utility>
#include <vector>
#include <gmock/gmock.h>
#include <gtest/gtest.h>
#include "infrastructure/record_extractor.hpp"

namespace {

using ::testing::_;
using ::testing::NiceMock;
using ::testing::Ref;

struct MockReplaceRecords {
    MOCK_METHOD(std::vector<record>, replace_records, (evaluation&, const cut_region&, const cut_call&, record));
};

// The evaluation of arguments (false, true) has records at the interior 10 (true) and 11 (false), which owns `deep`.
// The cut row says what the cut saw (two edges, true and false, then the two arguments) and gave (true). The replacer
// mock takes the interior out and places the call record, as the real one does. The helper's copies are 100 and 101 and its edge params 102 and 103; the call node is 200.
struct RecordExtractorTest : public ::testing::Test {
    NiceMock<MockReplaceRecords> replace_records;
    record_extractor<NiceMock<MockReplaceRecords>> sut{replace_records};

    std::shared_ptr<const expression> syntax =
        std::make_shared<const expression>(expression{.parameter_count = 2, .roots = {10}, .nodes = {}});
    std::shared_ptr<expression> helper_expression =
        std::make_shared<expression>(expression{.parameter_count = 4, .roots = {100}, .nodes = {}});
    std::shared_ptr<const function_definition> helper = std::make_shared<const function_definition>(function_definition{
        .name = "helper", .parameter_count = 4, .callable = {}, .expression = helper_expression});
    evaluation extracted_from{.expression = syntax, .arguments = {false, true}, .records = {}, .owners = {}};
    record trace_record{.output = false, .steps = 0, .evaluations = {}};
    evaluation* deep = nullptr;
    cut_region region{.interior = {10, 11}, .edges = {12, 13}, .reads_arguments = true};
    cut_row row{.evaluation = &extracted_from,
                .trace_record = &trace_record,
                .example = example{.inputs = {true, false, false, true}, .output = true},
                .interior_steps = 7};
    extracted_cut made{.helper = helper,
                       .call = cut_call{.call_node = 200, .param_nodes = {}},
                       .copied = {{10, 100}, {11, 101}},
                       .edge_params = {102, 103}};

    void SetUp() override {
        std::unique_ptr<evaluation> made_deep =
            std::make_unique<evaluation>(evaluation{.expression = syntax, .arguments = {}, .records = {}, .owners = {}});
        deep = made_deep.get();
        extracted_from.records.emplace(10, record{.output = true, .steps = 3, .evaluations = {}});
        extracted_from.records.emplace(11, record{.output = false, .steps = 4, .evaluations = {}});
        extracted_from.records.at(11).evaluations.push_back(std::move(made_deep));
        ON_CALL(replace_records, replace_records(_, _, _, _))
            .WillByDefault([](evaluation& replaced, const cut_region& replaced_region, const cut_call& call,
                              record call_record) {
                std::vector<record> taken;
                for (const node_id inside : replaced_region.interior)
                    taken.push_back(std::move(replaced.records.extract(inside).mapped()));
                replaced.records.emplace(call.call_node, std::move(call_record));
                return taken;
            });
    }
    evaluation& helper_evaluation() { return *extracted_from.records.at(200).evaluations.front(); }
};

}

TEST_F(RecordExtractorTest, TheRecordsAreReplacedInTheRowsEvaluationByTheCallsRecord) {
    EXPECT_CALL(replace_records, replace_records(Ref(extracted_from), region, made.call, _)).Times(1);
    sut.extract_records(row, region, made);
}

TEST_F(RecordExtractorTest, TheCallRecordGivesWhatTheCutGaveAndIsChargedOneCall) {
    sut.extract_records(row, region, made);
    const record& call_record = extracted_from.records.at(200);
    EXPECT_TRUE(call_record.output);
    EXPECT_EQ(call_record.steps, k_call_steps);
}

TEST_F(RecordExtractorTest, TheCallRecordOwnsOneEvaluationOfTheHelperOnWhatTheCutSaw) {
    sut.extract_records(row, region, made);
    ASSERT_EQ(extracted_from.records.at(200).evaluations.size(), 1u);
    EXPECT_EQ(helper_evaluation().expression, helper_expression);
    ASSERT_EQ(helper_evaluation().arguments.size(), 4u);
    EXPECT_EQ(helper_evaluation().arguments, (std::vector<bool>{true, false, false, true}));
}

TEST_F(RecordExtractorTest, TheInteriorsRecordsMoveIntoTheHelpersEvaluationUnderTheirCopiesIds) {
    sut.extract_records(row, region, made);
    EXPECT_TRUE(helper_evaluation().records.at(100).output);
    EXPECT_EQ(helper_evaluation().records.at(100).steps, 3u);
    EXPECT_FALSE(helper_evaluation().records.at(101).output);
    EXPECT_EQ(helper_evaluation().records.at(101).steps, 4u);
    ASSERT_EQ(helper_evaluation().records.at(101).evaluations.size(), 1u);
    EXPECT_EQ(helper_evaluation().records.at(101).evaluations.front().get(), deep);
    EXPECT_FALSE(extracted_from.records.contains(10));
    EXPECT_FALSE(extracted_from.records.contains(11));
}

TEST_F(RecordExtractorTest, TheHelpersEdgeParamsGetTheEdgesValuesAndNoSteps) {
    sut.extract_records(row, region, made);
    EXPECT_TRUE(helper_evaluation().records.at(102).output);
    EXPECT_FALSE(helper_evaluation().records.at(103).output);
    EXPECT_EQ(helper_evaluation().records.at(102).steps, 0u);
    EXPECT_EQ(helper_evaluation().records.at(103).steps, 0u);
    EXPECT_TRUE(helper_evaluation().records.at(102).evaluations.empty());
    EXPECT_EQ(helper_evaluation().records.size(), 4u);
}

TEST_F(RecordExtractorTest, ACutWithNoEdgesGivesTheHelpersEvaluationTheInteriorsRecordsAlone) {
    const cut_region edgeless{.interior = {10, 11}, .edges = {}, .reads_arguments = true};
    const cut_row edgeless_row{.evaluation = &extracted_from,
                               .trace_record = &trace_record,
                               .example = example{.inputs = {false, true}, .output = true},
                               .interior_steps = 7};
    const extracted_cut edgeless_made{.helper = helper,
                                      .call = cut_call{.call_node = 200, .param_nodes = {201, 202}},
                                      .copied = {{10, 100}, {11, 101}},
                                      .edge_params = {}};
    sut.extract_records(edgeless_row, edgeless, edgeless_made);
    EXPECT_EQ(helper_evaluation().records.size(), 2u);
    EXPECT_EQ(helper_evaluation().arguments.size(), 2u);
}

TEST_F(RecordExtractorTest, TheCallNodeOwnsTheHelpersEvaluationWhoseOwnersAreTheCopiesOfOwners) {
    sut.extract_records(row, region, made);
    EXPECT_TRUE(extracted_from.owners.contains(200));
    EXPECT_EQ(helper_evaluation().owners, (std::set<node_id>{101}));
}
