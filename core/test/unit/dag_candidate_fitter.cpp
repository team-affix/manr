#include <memory>
#include <optional>
#include <vector>
#include <gmock/gmock.h>
#include <gtest/gtest.h>
#include "infrastructure/dag_candidate_fitter.hpp"

namespace {

using ::testing::_;
using ::testing::NiceMock;
using ::testing::Ref;
using ::testing::Return;

struct MockDetectCycle {
    MOCK_METHOD(bool, detect_cycle, (const function_definition&, const expression*), (const));
};
struct MockPlanWrite {
    MOCK_METHOD(std::optional<dag_write_plan>, plan_write,
                (const traced_cut&, const std::vector<dag_usage>&, const function_definition&), (const));
};
struct MockFindSlack {
    MOCK_METHOD(size_t, find_slack, (const record&), (const));
};
struct MockCountSteps {
    MOCK_METHOD(size_t, count_steps, (const record&), (const));
};
struct MockFitColumns {
    MOCK_METHOD(std::optional<record>, fit_columns, (const function_definition&, const example_columns&, size_t&),
                (const));
};

// One evaluation of the model under one trace record, in which nodes 7, 8 and 9 took 2, 3 and 5 steps. The plan frees
// 7; the trace record has 10 steps of slack, so the candidate may spend 10 + 2.
struct DagCandidateFitterTest : public ::testing::Test {
    NiceMock<MockDetectCycle> detect_cycle;
    NiceMock<MockPlanWrite> plan_write;
    NiceMock<MockFindSlack> find_slack;
    NiceMock<MockCountSteps> count_steps;
    NiceMock<MockFitColumns> fit_columns;
    dag_candidate_fitter<NiceMock<MockDetectCycle>, NiceMock<MockPlanWrite>, NiceMock<MockFindSlack>,
                         NiceMock<MockCountSteps>, NiceMock<MockFitColumns>>
        sut{detect_cycle, plan_write, find_slack, count_steps, fit_columns};
    expression model{.parameter_count = 1, .roots = {7}, .nodes = {}};
    record trace_record{.outputs = {}, .steps = 0, .evaluations = {}};
    evaluation evaluated{.expression = nullptr, .arguments = {}, .records = {}, .owners = {}};
    traced_cut traced;
    std::vector<dag_usage> usages{dag_usage{.parent = std::nullopt, .slot = 0}};
    std::shared_ptr<const function_definition> candidate = std::make_shared<const function_definition>(
        function_definition{.name = "candidate", .parameter_count = 1, .callable = {}, .expression = nullptr});

    void SetUp() override {
        evaluated.records.emplace(7, record{.outputs = bit_column::pack({true}), .steps = 2, .evaluations = {}});
        evaluated.records.emplace(8, record{.outputs = bit_column::pack({true}), .steps = 3, .evaluations = {}});
        evaluated.records.emplace(9, record{.outputs = bit_column::pack({true}), .steps = 5, .evaluations = {}});
        traced = traced_cut{
            .cut = cut{.expression = &model, .root = 7, .frontier = {}},
            .region = cut_region{.interior = {7}, .edges = {}, .reads_arguments = true},
            .signature = function_signature{.parameter_count = 1},
            .rows = {cut_row{.evaluation = &evaluated,
                             .trace_record = &trace_record,
                             .seen = example_columns{
                                 .inputs = columns{.row_count = 1, .bits = {bit_column::pack({true})}},
                                 .output = bit_column::pack({true})},
                             .interior_steps = 2}}};
        ON_CALL(detect_cycle, detect_cycle(_, _)).WillByDefault(Return(false));
        ON_CALL(plan_write, plan_write(_, _, _))
            .WillByDefault(Return(dag_write_plan{
                .added = 1, .freed = {7}, .helper_nodes_added = 0, .helper_nodes_freed = 0}));
        ON_CALL(find_slack, find_slack(_)).WillByDefault(Return(10));
        ON_CALL(count_steps, count_steps(_)).WillByDefault([](const record& counted) { return counted.steps; });
        ON_CALL(fit_columns, fit_columns(_, _, _)).WillByDefault([](auto&&...) {
            return std::optional<record>(record{.outputs = bit_column::pack({true}), .steps = 1, .evaluations = {}});
        });
    }
};

}

TEST_F(DagCandidateFitterTest, TheCandidateMaySpendTheSlackAndTheStepsOfTheNodesFreed) {
    EXPECT_CALL(fit_columns, fit_columns(Ref(*candidate), Ref(traced.rows[0].seen), _))
        .WillOnce([](const function_definition&, const example_columns&, size_t& remaining_steps) {
            EXPECT_EQ(remaining_steps, 12u);
            return std::optional<record>(record{.outputs = bit_column::pack({true}), .steps = 1, .evaluations = {}});
        });
    const std::optional<replacement> fitted = sut.fit_candidate(traced, usages, candidate);
    ASSERT_TRUE(fitted.has_value());
    EXPECT_EQ(fitted.value().candidate, candidate);
    ASSERT_EQ(fitted.value().rows.size(), 1u);
    EXPECT_EQ(fitted.value().rows[0].evaluation, &evaluated);
    EXPECT_EQ(fitted.value().rows[0].trace_record, &trace_record);
    EXPECT_EQ(fitted.value().rows[0].call.outputs, bit_column::pack({true}));
}

TEST_F(DagCandidateFitterTest, ACandidateTakingOtherInputsIsRefused) {
    const std::shared_ptr<const function_definition> wide = std::make_shared<const function_definition>(
        function_definition{.name = "wide", .parameter_count = 2, .callable = {}, .expression = nullptr});
    EXPECT_FALSE(sut.fit_candidate(traced, usages, wide).has_value());
}

TEST_F(DagCandidateFitterTest, ACandidateThatWouldMakeACycleIsRefused) {
    EXPECT_CALL(detect_cycle, detect_cycle(Ref(*candidate), &model)).WillOnce(Return(true));
    EXPECT_FALSE(sut.fit_candidate(traced, usages, candidate).has_value());
}

TEST_F(DagCandidateFitterTest, ACandidateThatCannotBeWrittenIsRefused) {
    EXPECT_CALL(plan_write, plan_write(Ref(traced), usages, Ref(*candidate))).WillOnce(Return(std::nullopt));
    EXPECT_FALSE(sut.fit_candidate(traced, usages, candidate).has_value());
}

TEST_F(DagCandidateFitterTest, ACandidateThatDisagreesOrRunsOutIsRefused) {
    EXPECT_CALL(fit_columns, fit_columns(_, _, _)).WillOnce([](auto&&...) { return std::optional<record>(); });
    EXPECT_FALSE(sut.fit_candidate(traced, usages, candidate).has_value());
}
