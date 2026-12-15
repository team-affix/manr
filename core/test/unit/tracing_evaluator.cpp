#include <memory>
#include <set>
#include <string>
#include <utility>
#include <vector>
#include <gtest/gtest.h>
#include "infrastructure/tracing_evaluator.hpp"
#include "value_objects/evaluation_failure.hpp"

namespace {

// Each definition takes one step from the counter and charges it to its record, and notes its name when run.
// e(x0, x1): 0 = and(1, 3), 1 = not(2), 2 = param 0, 3 = param 1.
struct TracingEvaluatorTest : public ::testing::Test {
    tracing_evaluator sut;

    std::vector<std::string> order;
    std::shared_ptr<const function_definition> make_definition(std::string name, size_t parameter_count,
                                                               function_definition::callable_t computed) {
        return std::make_shared<const function_definition>(function_definition{
            .name = name,
            .parameter_count = parameter_count,
            .callable =
                [this, name, computed](record& owner, size_t& remaining_steps, const std::vector<bool>& arguments) {
                    order.push_back(name);
                    remaining_steps -= 1;
                    owner.steps += 1;
                    return computed(owner, remaining_steps, arguments);
                },
            .expression = nullptr});
    }
    std::shared_ptr<const function_definition> conjunction =
        make_definition("and", 2, [](record&, size_t&, const std::vector<bool>& arguments) {
            return arguments[0] && arguments[1];
        });
    std::shared_ptr<const function_definition> negation =
        make_definition("not", 1, [](record&, size_t&, const std::vector<bool>& arguments) { return !arguments[0]; });
    std::shared_ptr<const expression> e = std::make_shared<const expression>(
        expression{.parameter_count = 2,
                   .roots = {0},
                   .nodes = {{0, node{.content = node::call{.definition = conjunction, .children = {1, 3}}}},
                             {1, node{.content = node::call{.definition = negation, .children = {2}}}},
                             {2, node{.content = node::param{.index = 0}}},
                             {3, node{.content = node::param{.index = 1}}}}});
    size_t remaining_steps = 10;

    std::unique_ptr<evaluation> evaluate_e() {
        return sut.evaluate(e, {false, true}, remaining_steps);
    }
};

}

TEST_F(TracingEvaluatorTest, TheRootsRecordHoldsTheExpressionsBit) {
    const std::unique_ptr<evaluation> made = evaluate_e();
    EXPECT_TRUE(made->records.at(0).output);
}

TEST_F(TracingEvaluatorTest, EveryNodeGetsARecord) {
    const std::unique_ptr<evaluation> made = evaluate_e();
    ASSERT_EQ(made->records.size(), 4u);
    EXPECT_TRUE(made->records.at(1).output);
    EXPECT_FALSE(made->records.at(2).output);
    EXPECT_TRUE(made->records.at(3).output);
}

TEST_F(TracingEvaluatorTest, EveryRootIsEvaluatedInOrder) {
    const std::shared_ptr<const expression> two_roots = std::make_shared<const expression>(
        expression{.parameter_count = 2,
                   .roots = {0, 4},
                   .nodes = {{0, node{.content = node::call{.definition = conjunction, .children = {1, 3}}}},
                             {1, node{.content = node::call{.definition = negation, .children = {2}}}},
                             {2, node{.content = node::param{.index = 0}}},
                             {3, node{.content = node::param{.index = 1}}},
                             {4, node{.content = node::call{.definition = negation, .children = {5}}}},
                             {5, node{.content = node::param{.index = 1}}}}});
    const std::unique_ptr<evaluation> made = sut.evaluate(two_roots, {false, true}, remaining_steps);
    ASSERT_EQ(made->records.size(), 6u);
    EXPECT_TRUE(made->records.at(0).output);
    EXPECT_FALSE(made->records.at(4).output);
    EXPECT_TRUE(made->records.at(5).output);
    EXPECT_EQ(order, (std::vector<std::string>{"not", "and", "not"}));
    EXPECT_EQ(remaining_steps, 7u);
}

TEST_F(TracingEvaluatorTest, TheEvaluationKeepsItsExpressionAndArguments) {
    const std::unique_ptr<evaluation> made = evaluate_e();
    EXPECT_EQ(made->expression, e);
    EXPECT_EQ(made->arguments, (std::vector<bool>{false, true}));
}

TEST_F(TracingEvaluatorTest, TheEvaluationKeepsItsExpressionAlive) {
    const std::weak_ptr<const expression> watched = e;
    const std::unique_ptr<evaluation> made = evaluate_e();
    e.reset();
    EXPECT_FALSE(watched.expired());
    EXPECT_EQ(made->expression->roots, (std::vector<node_id>{0}));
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
    EXPECT_EQ(order, (std::vector<std::string>{"not", "and"}));
}

TEST_F(TracingEvaluatorTest, ChildrenAreRunLeftToRight) {
    const std::shared_ptr<const function_definition> disjunction =
        make_definition("or", 2, [](record&, size_t&, const std::vector<bool>& arguments) {
            return arguments[0] || arguments[1];
        });
    const std::shared_ptr<const expression> both = std::make_shared<const expression>(
        expression{.parameter_count = 1,
                   .roots = {0},
                   .nodes = {{0, node{.content = node::call{.definition = conjunction, .children = {1, 3}}}},
                             {1, node{.content = node::call{.definition = negation, .children = {2}}}},
                             {2, node{.content = node::param{.index = 0}}},
                             {3, node{.content = node::call{.definition = disjunction, .children = {4, 5}}}},
                             {4, node{.content = node::param{.index = 0}}},
                             {5, node{.content = node::param{.index = 0}}}}});
    sut.evaluate(both, {true}, remaining_steps);
    EXPECT_EQ(order, (std::vector<std::string>{"not", "or", "and"}));
}

TEST_F(TracingEvaluatorTest, ACallIsHandedItsOwnRecordWhichKeepsTheEvaluationsMadeThere) {
    const std::shared_ptr<const function_definition> nesting =
        make_definition("nesting", 0, [](record& owner, size_t&, const std::vector<bool>&) {
            owner.evaluations.push_back(
                std::make_unique<evaluation>(evaluation{.expression = nullptr, .arguments = {}, .records = {}, .owners = {}}));
            return false;
        });
    const std::shared_ptr<const expression> nested = std::make_shared<const expression>(expression{
        .parameter_count = 0,
        .roots = {0},
        .nodes = {{0, node{.content = node::call{.definition = negation, .children = {1}}}},
                  {1, node{.content = node::call{.definition = nesting, .children = {}}}}}});
    const std::unique_ptr<evaluation> made = sut.evaluate(nested, {}, remaining_steps);
    EXPECT_EQ(made->records.at(1).evaluations.size(), 1u);
    EXPECT_TRUE(made->records.at(0).evaluations.empty());
}

TEST_F(TracingEvaluatorTest, TheOwnersAreExactlyTheNodesWhoseRecordsKeepEvaluations) {
    const std::shared_ptr<const function_definition> nesting =
        make_definition("nesting", 0, [](record& owner, size_t&, const std::vector<bool>&) {
            owner.evaluations.push_back(std::make_unique<evaluation>(
                evaluation{.expression = nullptr, .arguments = {}, .records = {}, .owners = {}}));
            return false;
        });
    const std::shared_ptr<const expression> nested = std::make_shared<const expression>(expression{
        .parameter_count = 1,
        .roots = {0},
        .nodes = {{0, node{.content = node::call{.definition = conjunction, .children = {1, 3}}}},
                  {1, node{.content = node::call{.definition = negation, .children = {2}}}},
                  {2, node{.content = node::call{.definition = nesting, .children = {}}}},
                  {3, node{.content = node::param{.index = 0}}}}});
    const std::unique_ptr<evaluation> made = sut.evaluate(nested, {true}, remaining_steps);
    EXPECT_EQ(made->owners, (std::set<node_id>{2}));
}

TEST_F(TracingEvaluatorTest, AnEvaluationWhereNoCallMakesAnEvaluationHasNoOwners) {
    const std::unique_ptr<evaluation> made = evaluate_e();
    EXPECT_TRUE(made->owners.empty());
}

TEST_F(TracingEvaluatorTest, ACallWithNoChildrenRunsOnNoArguments) {
    const std::shared_ptr<const function_definition> truth =
        make_definition("true", 0, [](record&, size_t&, const std::vector<bool>& arguments) {
            return arguments.empty();
        });
    const std::shared_ptr<const expression> constant = std::make_shared<const expression>(
        expression{.parameter_count = 0,
                   .roots = {0},
                   .nodes = {{0, node{.content = node::call{.definition = truth, .children = {}}}}}});
    const std::unique_ptr<evaluation> made = sut.evaluate(constant, {}, remaining_steps);
    EXPECT_TRUE(made->records.at(0).output);
}

TEST_F(TracingEvaluatorTest, AFailingCallAbandonsTheEvaluation) {
    const std::shared_ptr<const function_definition> failing =
        make_definition("failing", 0, [](record&, size_t&, const std::vector<bool>&) -> bool {
            throw evaluation_failure{.reason = evaluation_failure::reason_t::size_limit_exceeded};
        });
    const std::shared_ptr<const expression> failed = std::make_shared<const expression>(expression{
        .parameter_count = 0,
        .roots = {0},
        .nodes = {{0, node{.content = node::call{.definition = negation, .children = {1}}}},
                  {1, node{.content = node::call{.definition = failing, .children = {}}}}}});
    EXPECT_THROW(sut.evaluate(failed, {}, remaining_steps), evaluation_failure);
    EXPECT_EQ(order, (std::vector<std::string>{"failing"}));
}
