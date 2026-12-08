#include <any>
#include <memory>
#include <string>
#include <typeindex>
#include <utility>
#include <vector>
#include <gtest/gtest.h>
#include "infrastructure/tracing_evaluator.hpp"
#include "value_objects/evaluation_failure.hpp"
#include "value_objects/function_value.hpp"
#include "value_objects/type.hpp"

namespace {

// Each definition takes one step from the counter and charges it to its record, and notes its name when run.
// e(int, int): 0 = subtract(1, 3), 1 = negate(2), 2 = param 0, 3 = param 1.
struct TracingEvaluatorTest : public ::testing::Test {
    tracing_evaluator sut;

    std::vector<std::string> order;
    type int_type{.content = std::type_index(typeid(int))};
    std::shared_ptr<const function_definition> make_definition(std::string name,
                                                               function_definition::callable_t computed) {
        return std::make_shared<const function_definition>(function_definition{
            .name = name,
            .function_type = nullptr,
            .callable =
                [this, name, computed](record& owner, size_t& remaining_steps, const std::any* arguments) {
                    order.push_back(name);
                    remaining_steps -= 1;
                    owner.steps += 1;
                    return computed(owner, remaining_steps, arguments);
                },
            .expression = nullptr});
    }
    std::shared_ptr<const function_definition> subtract =
        make_definition("subtract", [](record&, size_t&, const std::any* arguments) {
            return std::any(std::any_cast<int>(arguments[0]) - std::any_cast<int>(arguments[1]));
        });
    std::shared_ptr<const function_definition> negate =
        make_definition("negate", [](record&, size_t&, const std::any* arguments) {
            return std::any(-std::any_cast<int>(arguments[0]));
        });
    std::shared_ptr<const expression> e = std::make_shared<const expression>(
        expression{.parameter_types = {&int_type, &int_type},
                   .root = 0,
                   .nodes = {{0, node{.content = node::call{.definition = subtract, .children = {1, 3}}}},
                             {1, node{.content = node::call{.definition = negate, .children = {2}}}},
                             {2, node{.content = node::param{.index = 0}}},
                             {3, node{.content = node::param{.index = 1}}}}});
    size_t remaining_steps = 10;

    std::unique_ptr<evaluation> evaluate_e() {
        return sut.evaluate(e, {std::any(4), std::any(9)}, remaining_steps);
    }
};

}

TEST_F(TracingEvaluatorTest, TheRootsRecordHoldsTheExpressionsValue) {
    const std::unique_ptr<evaluation> made = evaluate_e();
    EXPECT_EQ(std::any_cast<int>(made->records.at(0).output), -13);
}

TEST_F(TracingEvaluatorTest, EveryNodeGetsARecord) {
    const std::unique_ptr<evaluation> made = evaluate_e();
    ASSERT_EQ(made->records.size(), 4u);
    EXPECT_EQ(std::any_cast<int>(made->records.at(1).output), -4);
    EXPECT_EQ(std::any_cast<int>(made->records.at(2).output), 4);
    EXPECT_EQ(std::any_cast<int>(made->records.at(3).output), 9);
}

TEST_F(TracingEvaluatorTest, TheEvaluationKeepsItsExpressionAndArguments) {
    const std::unique_ptr<evaluation> made = evaluate_e();
    EXPECT_EQ(made->expression, e);
    ASSERT_EQ(made->arguments.size(), 2u);
    EXPECT_EQ(std::any_cast<int>(made->arguments[0]), 4);
    EXPECT_EQ(std::any_cast<int>(made->arguments[1]), 9);
}

TEST_F(TracingEvaluatorTest, TheEvaluationKeepsItsExpressionAlive) {
    const std::weak_ptr<const expression> watched = e;
    const std::unique_ptr<evaluation> made = evaluate_e();
    e.reset();
    EXPECT_FALSE(watched.expired());
    EXPECT_EQ(made->expression->root, 0u);
}

TEST_F(TracingEvaluatorTest, AParamTakesNoStepAndMakesNoEvaluation) {
    const std::unique_ptr<evaluation> made = evaluate_e();
    EXPECT_EQ(made->records.at(2).steps, 0u);
    EXPECT_TRUE(made->records.at(2).evaluations.empty());
}

TEST_F(TracingEvaluatorTest, EachCallsRecordHoldsOnlyTheStepsChargedAtIt) {
    const std::unique_ptr<evaluation> made = evaluate_e();
    EXPECT_EQ(made->records.at(0).steps, 1u);
    EXPECT_EQ(made->records.at(1).steps, 1u);
}

TEST_F(TracingEvaluatorTest, TheCallsSpendTheCounter) {
    evaluate_e();
    EXPECT_EQ(remaining_steps, 8u);
}

TEST_F(TracingEvaluatorTest, ChildrenAreRunBeforeTheirCall) {
    evaluate_e();
    EXPECT_EQ(order, (std::vector<std::string>{"negate", "subtract"}));
}

TEST_F(TracingEvaluatorTest, ChildrenAreRunLeftToRight) {
    const std::shared_ptr<const expression> both = std::make_shared<const expression>(
        expression{.parameter_types = {&int_type},
                   .root = 0,
                   .nodes = {{0, node{.content = node::call{.definition = subtract, .children = {1, 3}}}},
                             {1, node{.content = node::call{.definition = negate, .children = {2}}}},
                             {2, node{.content = node::param{.index = 0}}},
                             {3, node{.content = node::call{.definition = subtract, .children = {4, 5}}}},
                             {4, node{.content = node::param{.index = 0}}},
                             {5, node{.content = node::param{.index = 0}}}}});
    sut.evaluate(both, {std::any(1)}, remaining_steps);
    EXPECT_EQ(order, (std::vector<std::string>{"negate", "subtract", "subtract"}));
}

TEST_F(TracingEvaluatorTest, ACallIsHandedItsOwnRecordWhichKeepsTheEvaluationsMadeThere) {
    const std::shared_ptr<const function_definition> nesting =
        make_definition("nesting", [](record& owner, size_t&, const std::any*) {
            owner.evaluations.push_back(
                std::make_unique<evaluation>(evaluation{.expression = nullptr, .arguments = {}, .records = {}}));
            return std::any(0);
        });
    const std::shared_ptr<const expression> nested = std::make_shared<const expression>(expression{
        .parameter_types = {},
        .root = 0,
        .nodes = {{0, node{.content = node::call{.definition = negate, .children = {1}}}},
                  {1, node{.content = node::call{.definition = nesting, .children = {}}}}}});
    const std::unique_ptr<evaluation> made = sut.evaluate(nested, {}, remaining_steps);
    EXPECT_EQ(made->records.at(1).evaluations.size(), 1u);
    EXPECT_TRUE(made->records.at(0).evaluations.empty());
}

TEST_F(TracingEvaluatorTest, ACallWithNoChildrenRunsOnNoArguments) {
    const std::shared_ptr<const function_definition> seven =
        make_definition("seven", [](record&, size_t&, const std::any*) { return std::any(7); });
    const std::shared_ptr<const expression> constant = std::make_shared<const expression>(expression{
        .parameter_types = {}, .root = 0, .nodes = {{0, node{.content = node::call{.definition = seven, .children = {}}}}}});
    const std::unique_ptr<evaluation> made = sut.evaluate(constant, {}, remaining_steps);
    EXPECT_EQ(std::any_cast<int>(made->records.at(0).output), 7);
}

TEST_F(TracingEvaluatorTest, AReferenceGivesItsDefinitionAsAFunctionValueWithNothingCaptured) {
    const std::shared_ptr<const expression> referring = std::make_shared<const expression>(expression{
        .parameter_types = {}, .root = 0, .nodes = {{0, node{.content = node::reference{.definition = negate}}}}});
    const std::unique_ptr<evaluation> made = sut.evaluate(referring, {}, remaining_steps);
    const function_value& output = std::any_cast<const function_value&>(made->records.at(0).output);
    EXPECT_EQ(output.definition, negate);
    EXPECT_TRUE(output.captured.empty());
    EXPECT_EQ(made->records.at(0).steps, 0u);
    EXPECT_EQ(remaining_steps, 10u);
}

TEST_F(TracingEvaluatorTest, AReferenceIsHandedToItsCallAsAFunctionValue) {
    const std::shared_ptr<const function_definition> apply =
        make_definition("apply", [](record& owner, size_t& steps, const std::any* arguments) {
            const function_value& applied = std::any_cast<const function_value&>(arguments[0]);
            return applied.definition->callable(owner, steps, &arguments[1]);
        });
    const std::shared_ptr<const expression> applying = std::make_shared<const expression>(
        expression{.parameter_types = {&int_type},
                   .root = 0,
                   .nodes = {{0, node{.content = node::call{.definition = apply, .children = {1, 2}}}},
                             {1, node{.content = node::reference{.definition = negate}}},
                             {2, node{.content = node::param{.index = 0}}}}});
    const std::unique_ptr<evaluation> made = sut.evaluate(applying, {std::any(3)}, remaining_steps);
    EXPECT_EQ(std::any_cast<int>(made->records.at(0).output), -3);
    EXPECT_EQ(made->records.at(0).steps, 2u);
}

TEST_F(TracingEvaluatorTest, AFailingCallAbandonsTheEvaluation) {
    const std::shared_ptr<const function_definition> failing =
        make_definition("failing", [](record&, size_t&, const std::any*) -> std::any {
            throw evaluation_failure{.reason = evaluation_failure::reason_t::size_limit_exceeded};
        });
    const std::shared_ptr<const expression> failed = std::make_shared<const expression>(expression{
        .parameter_types = {},
        .root = 0,
        .nodes = {{0, node{.content = node::call{.definition = negate, .children = {1}}}},
                  {1, node{.content = node::call{.definition = failing, .children = {}}}}}});
    EXPECT_THROW(sut.evaluate(failed, {}, remaining_steps), evaluation_failure);
    EXPECT_EQ(order, (std::vector<std::string>{"failing"}));
}
