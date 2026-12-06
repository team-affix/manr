#include <any>
#include <memory>
#include <optional>
#include <utility>
#include <vector>
#include <gmock/gmock.h>
#include <gtest/gtest.h>
#include "infrastructure/invocation_registry.hpp"
#include "infrastructure/model_tracer.hpp"

namespace {

using ::testing::_;
using ::testing::InSequence;
using ::testing::NiceMock;
using ::testing::Ref;
using owned_t = std::unique_ptr<invocation, invocation_releaser>;

struct MockTryTrace {
    MOCK_METHOD(std::optional<record>, try_trace, (const function_definition&, const example&, size_t&));
};
struct MockAcceptInvocation {
    MOCK_METHOD(void, accept_invocation, (invocation&));
};
struct MockSetStepBudget {
    MOCK_METHOD(void, set_step_budget, (size_t));
};
struct MockInsertDataRow {
    MOCK_METHOD(void, insert_row, (invocation*, size_t));
    void insert_data_row(owned_t root, size_t steps) {
        insert_row(root.get(), steps);
        kept.push_back(std::move(root));
    }
    std::vector<owned_t> kept;
};

// The registry only builds the invocations the tracer mock hands out. It is declared first, to outlive them.
struct ModelTracerTest : public ::testing::Test {
    invocation_registry registry;
    NiceMock<MockTryTrace> try_trace;
    NiceMock<MockAcceptInvocation> accept_invocation;
    NiceMock<MockSetStepBudget> set_step_budget;
    NiceMock<MockInsertDataRow> insert_data_row;
    model_tracer<NiceMock<MockTryTrace>, NiceMock<MockAcceptInvocation>, NiceMock<MockSetStepBudget>,
                 NiceMock<MockInsertDataRow>>
        sut{try_trace, accept_invocation, set_step_budget, insert_data_row};

    std::shared_ptr<const body> syntax = std::make_shared<const body>(std::vector<const type*>{});
    function_definition model{.name = "model", .function_type = nullptr, .callable = {}};
    std::vector<example> examples{example{.inputs = {std::any(1)}, .output = std::any(2)},
                                  example{.inputs = {std::any(5)}, .output = std::any(6)}};
    std::vector<invocation*> made;

    // Traces every example, spending as many steps as the example's input.
    void trace_all() {
        ON_CALL(try_trace, try_trace(_, _, _))
            .WillByDefault([this](const function_definition&, const example& seen, size_t& remaining_steps) {
                const size_t steps = std::any_cast<int>(seen.inputs[0]);
                remaining_steps -= steps;
                record call_record{.output = seen.output, .steps = steps, .subcalls = {}};
                call_record.subcalls.push_back(registry.make_invocation(syntax, {}));
                made.push_back(call_record.subcalls.front().get());
                return std::optional<record>(std::move(call_record));
            });
    }
};

}

TEST_F(ModelTracerTest, EveryExampleIsTracedOnTheModelUnderAFreshBudget) {
    trace_all();
    std::vector<size_t> budgets;
    EXPECT_CALL(try_trace, try_trace(Ref(model), _, _))
        .Times(2)
        .WillRepeatedly([this, &budgets](const function_definition&, const example& seen, size_t& remaining_steps) {
            budgets.push_back(remaining_steps);
            remaining_steps = 0;
            record call_record{.output = seen.output, .steps = 0, .subcalls = {}};
            call_record.subcalls.push_back(registry.make_invocation(syntax, {}));
            return std::optional<record>(std::move(call_record));
        });
    EXPECT_TRUE(sut.try_trace_model(model, examples, 30));
    EXPECT_EQ(budgets, (std::vector<size_t>{30, 30}));
}

TEST_F(ModelTracerTest, EachRootIsAcceptedThenBecomesADataRowWithTheStepsItsCallTook) {
    trace_all();
    {
        InSequence ordered;
        EXPECT_CALL(accept_invocation, accept_invocation(_)).Times(1);
        EXPECT_CALL(insert_data_row, insert_row(_, 1)).Times(1);
        EXPECT_CALL(accept_invocation, accept_invocation(_)).Times(1);
        EXPECT_CALL(insert_data_row, insert_row(_, 5)).Times(1);
    }
    EXPECT_TRUE(sut.try_trace_model(model, examples, 30));
    ASSERT_EQ(insert_data_row.kept.size(), 2u);
    EXPECT_EQ(insert_data_row.kept[0].get(), made[0]);
    EXPECT_EQ(insert_data_row.kept[1].get(), made[1]);
}

TEST_F(ModelTracerTest, TheBudgetIsKeptWhenEveryExampleTraces) {
    trace_all();
    EXPECT_CALL(set_step_budget, set_step_budget(30)).Times(1);
    EXPECT_TRUE(sut.try_trace_model(model, examples, 30));
}

TEST_F(ModelTracerTest, TheBudgetDefaultsToTheCoresStepBudget) {
    trace_all();
    EXPECT_CALL(set_step_budget, set_step_budget(k_core_default_step_budget)).Times(1);
    EXPECT_TRUE(sut.try_trace_model(model, examples));
}

TEST_F(ModelTracerTest, OneExampleThatDoesNotTraceKeepsNothing) {
    trace_all();
    EXPECT_CALL(try_trace, try_trace(_, _, _))
        .WillOnce([this](const function_definition&, const example& seen, size_t&) {
            record call_record{.output = seen.output, .steps = 0, .subcalls = {}};
            call_record.subcalls.push_back(registry.make_invocation(syntax, {}));
            return std::optional<record>(std::move(call_record));
        })
        .WillOnce([](const function_definition&, const example&, size_t&) { return std::optional<record>(); });
    EXPECT_CALL(accept_invocation, accept_invocation(_)).Times(0);
    EXPECT_CALL(set_step_budget, set_step_budget(_)).Times(0);
    EXPECT_CALL(insert_data_row, insert_row(_, _)).Times(0);
    EXPECT_FALSE(sut.try_trace_model(model, examples, 30));
    EXPECT_TRUE(registry.get_scratch_invocations(syntax.get()).empty());
}

TEST_F(ModelTracerTest, NoExamplesTraceTrivially) {
    EXPECT_CALL(try_trace, try_trace(_, _, _)).Times(0);
    EXPECT_TRUE(sut.try_trace_model(model, {}, 30));
}
