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

// The evaluation has three rows and the argument columns (0 1 1) and (1 1 0). It has records at the interior 10
// ((1 0 1)) and 11 ((0 1 0)), which owns `deep`. The cut row says what the cut saw, by column (two edges, (1 0 0) and
// (0 0 1), then the two arguments) and gave ((1 0 1)). The replacer mock takes the interior out and places the call
// record, as the real one does. The helper's copies are 100 and 101 and its edge params 102 and 103; the call node is
// 200.
struct RecordExtractorTest : public ::testing::Test {
    NiceMock<MockReplaceRecords> replace_records;
    record_extractor<NiceMock<MockReplaceRecords>> sut{replace_records};

    std::shared_ptr<const expression> syntax =
        std::make_shared<const expression>(expression{.parameter_count = 2, .roots = {10}, .nodes = {}});
    std::shared_ptr<expression> helper_expression =
        std::make_shared<expression>(expression{.parameter_count = 4, .roots = {100}, .nodes = {}});
    std::shared_ptr<const function_definition> helper = std::make_shared<const function_definition>(function_definition{
        .name = "helper", .parameter_count = 4, .callable = {}, .expression = helper_expression});
    evaluation extracted_from{.expression = syntax,
                              .arguments = columns{.row_count = 3, .bits = {bit_column::pack({false, true, true}),
                                                                            bit_column::pack({true, true, false})}},
                              .records = {},
                              .owners = {}};
    record trace_record{.outputs = {}, .steps = 0, .evaluations = {}};
    evaluation* deep = nullptr;
    cut_region region{.interior = {10, 11}, .edges = {12, 13}, .reads_arguments = true};
    cut_row row{.evaluation = &extracted_from,
                .trace_record = &trace_record,
                .seen = example_columns{.inputs = columns{.row_count = 3,
                                                          .bits = {bit_column::pack({true, false, false}),
                                                                   bit_column::pack({false, false, true}),
                                                                   bit_column::pack({false, true, true}),
                                                                   bit_column::pack({true, true, false})}},
                                        .output = bit_column::pack({true, false, true})},
                .interior_steps = 7};
    extracted_cut made{.helper = helper,
                       .call = cut_call{.call_node = 200, .param_nodes = {}},
                       .copied = {{10, 100}, {11, 101}},
                       .edge_params = {102, 103}};
    std::vector<record> handed;

    void SetUp() override {
        std::unique_ptr<evaluation> made_deep = std::make_unique<evaluation>(evaluation{
            .expression = syntax, .arguments = columns{.row_count = 3, .bits = {}}, .records = {}, .owners = {}});
        deep = made_deep.get();
        extracted_from.records.emplace(10, record{.outputs = bit_column::pack({true, false, true}), .steps = 3,
                                                  .evaluations = {}});
        extracted_from.records.emplace(11, record{.outputs = bit_column::pack({false, true, false}), .steps = 4,
                                                  .evaluations = {}});
        extracted_from.records.at(11).evaluations.push_back(std::move(made_deep));
        extracted_from.owners.insert(11);
        ON_CALL(replace_records, replace_records(_, _, _, _))
            .WillByDefault([](evaluation& replaced, const cut_region& replaced_region, const cut_call& call,
                              record call_record) {
                std::vector<record> taken;
                for (const node_id inside : replaced_region.interior) {
                    replaced.owners.erase(inside);
                    taken.push_back(std::move(replaced.records.extract(inside).mapped()));
                }
                replaced.records.emplace(call.call_node, std::move(call_record));
                return taken;
            });
    }
    evaluation& helper_evaluation() { return *extracted_from.records.at(200).evaluations.front(); }
};

}

TEST_F(RecordExtractorTest, TheRecordsAreReplacedInTheRowsEvaluationByTheCallsRecord) {
    EXPECT_CALL(replace_records, replace_records(Ref(extracted_from), region, made.call, _))
        .WillOnce([](evaluation& replaced, const cut_region&, const cut_call&, record call_record) {
            EXPECT_EQ(call_record.outputs, bit_column::pack({true, false, true}));
            EXPECT_EQ(call_record.steps, k_call_steps);
            EXPECT_TRUE(call_record.evaluations.empty());
            std::vector<record> taken;
            for (const node_id inside : {10, 11})
                taken.push_back(std::move(replaced.records.extract(inside).mapped()));
            replaced.records.emplace(200, std::move(call_record));
            return taken;
        });
    sut.extract_records(row, region, made);
}

TEST_F(RecordExtractorTest, TheCallRecordGivesTheColumnTheCutGaveAndIsChargedOneCall) {
    sut.extract_records(row, region, made);
    const record& call_record = extracted_from.records.at(200);
    EXPECT_EQ(call_record.outputs, bit_column::pack({true, false, true}));
    EXPECT_EQ(call_record.steps, k_call_steps);
}

TEST_F(RecordExtractorTest, TheCallRecordOwnsOneEvaluationOfTheHelperOnTheColumnsTheCutSaw) {
    sut.extract_records(row, region, made);
    ASSERT_EQ(extracted_from.records.at(200).evaluations.size(), 1u);
    EXPECT_EQ(helper_evaluation().expression, helper_expression);
    EXPECT_EQ(helper_evaluation().arguments.row_count, 3u);
    EXPECT_EQ(helper_evaluation().arguments, row.seen.inputs);
}

TEST_F(RecordExtractorTest, TheInteriorsRecordsMoveIntoTheHelpersEvaluationUnderTheirCopiesIds) {
    sut.extract_records(row, region, made);
    EXPECT_EQ(helper_evaluation().records.at(100).outputs, bit_column::pack({true, false, true}));
    EXPECT_EQ(helper_evaluation().records.at(100).steps, 3u);
    EXPECT_EQ(helper_evaluation().records.at(101).outputs, bit_column::pack({false, true, false}));
    EXPECT_EQ(helper_evaluation().records.at(101).steps, 4u);
    ASSERT_EQ(helper_evaluation().records.at(101).evaluations.size(), 1u);
    EXPECT_EQ(helper_evaluation().records.at(101).evaluations.front().get(), deep);
    EXPECT_FALSE(extracted_from.records.contains(10));
    EXPECT_FALSE(extracted_from.records.contains(11));
}

TEST_F(RecordExtractorTest, EachHelperEdgeParamGetsItsEdgesColumnAndNoSteps) {
    sut.extract_records(row, region, made);
    EXPECT_EQ(helper_evaluation().records.at(102).outputs, bit_column::pack({true, false, false}));
    EXPECT_EQ(helper_evaluation().records.at(103).outputs, bit_column::pack({false, false, true}));
    EXPECT_EQ(helper_evaluation().records.at(102).steps, 0u);
    EXPECT_EQ(helper_evaluation().records.at(103).steps, 0u);
    EXPECT_TRUE(helper_evaluation().records.at(102).evaluations.empty());
    EXPECT_TRUE(helper_evaluation().records.at(103).evaluations.empty());
    EXPECT_EQ(helper_evaluation().records.size(), 4u);
}

TEST_F(RecordExtractorTest, ACutWithNoEdgesGivesTheHelpersEvaluationTheInteriorsRecordsAlone) {
    const cut_region edgeless{.interior = {10, 11}, .edges = {}, .reads_arguments = true};
    const cut_row edgeless_row{
        .evaluation = &extracted_from,
        .trace_record = &trace_record,
        .seen = example_columns{.inputs = extracted_from.arguments, .output = bit_column::pack({true, false, true})},
        .interior_steps = 7};
    const extracted_cut edgeless_made{.helper = helper,
                                      .call = cut_call{.call_node = 200, .param_nodes = {201, 202}},
                                      .copied = {{10, 100}, {11, 101}},
                                      .edge_params = {}};
    sut.extract_records(edgeless_row, edgeless, edgeless_made);
    EXPECT_EQ(helper_evaluation().records.size(), 2u);
    EXPECT_EQ(helper_evaluation().arguments,
              (columns{.row_count = 3, .bits = {bit_column::pack({false, true, true}),
                                                bit_column::pack({true, true, false})}}));
}

TEST_F(RecordExtractorTest, TheCallNodeOwnsTheHelpersEvaluationWhoseOwnersAreTheCopiesOfOwners) {
    sut.extract_records(row, region, made);
    EXPECT_EQ(extracted_from.owners, (std::set<node_id>{200}));
    EXPECT_EQ(helper_evaluation().owners, (std::set<node_id>{101}));
}
