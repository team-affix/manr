#include <memory>
#include <utility>
#include <vector>
#include <gmock/gmock.h>
#include <gtest/gtest.h>
#include "infrastructure/expression_invoker.hpp"
#include "value_objects/evaluation_failure.hpp"

namespace {

using ::testing::_;
using ::testing::NiceMock;

struct MockEvaluate {
    MOCK_METHOD(std::unique_ptr<evaluation>, evaluate,
                (std::shared_ptr<const expression>, std::vector<bool>, size_t&), (const));
};

// invoked(x0, x1): its first root is node 3, its second node 4.
struct ExpressionInvokerTest : public ::testing::Test {
    NiceMock<MockEvaluate> evaluate;

    std::shared_ptr<const expression> invoked =
        std::make_shared<const expression>(expression{.parameter_count = 2, .roots = {3, 4}, .nodes = {}});
    expression_invoker<NiceMock<MockEvaluate>> sut{evaluate, invoked};

    record owner{.output = false, .steps = 0, .evaluations = {}};
    size_t remaining_steps = 10;
    std::vector<bool> arguments{true, false};

    // An evaluation whose first root gives `output`, whose second root gives the opposite, and that spends two steps.
    void evaluate_to(bool output) {
        ON_CALL(evaluate, evaluate(_, _, _))
            .WillByDefault([output](std::shared_ptr<const expression> e, std::vector<bool> values,
                                    size_t& remaining) {
                remaining -= 2;
                std::unique_ptr<evaluation> made = std::make_unique<evaluation>(
                    evaluation{.expression = e, .arguments = std::move(values), .records = {}, .owners = {}});
                made->records.emplace(1, record{.output = !output, .steps = 0, .evaluations = {}});
                made->records.emplace(e->roots[0], record{.output = output, .steps = 1, .evaluations = {}});
                made->records.emplace(e->roots[1], record{.output = !output, .steps = 1, .evaluations = {}});
                return made;
            });
    }
};

}

TEST_F(ExpressionInvokerTest, ItReturnsTheBitOfTheExpressionsFirstRoot) {
    evaluate_to(true);
    EXPECT_TRUE(sut(owner, remaining_steps, arguments));
    evaluate_to(false);
    EXPECT_FALSE(sut(owner, remaining_steps, arguments));
}

TEST_F(ExpressionInvokerTest, ItEvaluatesItsExpressionOnTheArguments) {
    EXPECT_CALL(evaluate, evaluate(invoked, std::vector<bool>{true, false}, _))
        .WillOnce([](std::shared_ptr<const expression> e, std::vector<bool> values, size_t&) {
            std::unique_ptr<evaluation> made = std::make_unique<evaluation>(
                evaluation{.expression = e, .arguments = std::move(values), .records = {}, .owners = {}});
            made->records.emplace(3, record{.output = false, .steps = 0, .evaluations = {}});
            return made;
        });
    sut(owner, remaining_steps, arguments);
}

TEST_F(ExpressionInvokerTest, ItEvaluatesUnderTheCounterItIsHanded) {
    EXPECT_CALL(evaluate, evaluate(_, _, _))
        .WillOnce([this](std::shared_ptr<const expression> e, std::vector<bool>, size_t& remaining) {
            EXPECT_EQ(&remaining, &remaining_steps);
            std::unique_ptr<evaluation> made =
                std::make_unique<evaluation>(evaluation{.expression = e, .arguments = {}, .records = {}, .owners = {}});
            made->records.emplace(3, record{.output = false, .steps = 0, .evaluations = {}});
            return made;
        });
    sut(owner, remaining_steps, arguments);
}

TEST_F(ExpressionInvokerTest, TheRecordBeingComputedTakesTheEvaluation) {
    evaluate_to(true);
    sut(owner, remaining_steps, arguments);
    ASSERT_EQ(owner.evaluations.size(), 1u);
    EXPECT_EQ(owner.evaluations[0]->expression, invoked);
    EXPECT_EQ(owner.evaluations[0]->records.size(), 3u);
}

TEST_F(ExpressionInvokerTest, TheEvaluationGoesAfterThoseTheRecordAlreadyHas) {
    owner.evaluations.push_back(
        std::make_unique<evaluation>(evaluation{.expression = nullptr, .arguments = {}, .records = {}, .owners = {}}));
    evaluate_to(true);
    sut(owner, remaining_steps, arguments);
    ASSERT_EQ(owner.evaluations.size(), 2u);
    EXPECT_EQ(owner.evaluations[0]->expression, nullptr);
    EXPECT_EQ(owner.evaluations[1]->expression, invoked);
}

TEST_F(ExpressionInvokerTest, ItChargesNoStepsToTheRecordItself) {
    evaluate_to(true);
    sut(owner, remaining_steps, arguments);
    EXPECT_EQ(owner.steps, 0u);
    EXPECT_EQ(remaining_steps, 8u);
}

TEST_F(ExpressionInvokerTest, AnExpressionWithNoParametersIsEvaluatedOnNoArguments) {
    const std::shared_ptr<const expression> nullary =
        std::make_shared<const expression>(expression{.parameter_count = 0, .roots = {3}, .nodes = {}});
    const expression_invoker<NiceMock<MockEvaluate>> nullary_sut{evaluate, nullary};
    EXPECT_CALL(evaluate, evaluate(nullary, _, _))
        .WillOnce([](std::shared_ptr<const expression> e, std::vector<bool> values, size_t&) {
            EXPECT_TRUE(values.empty());
            std::unique_ptr<evaluation> made =
                std::make_unique<evaluation>(evaluation{.expression = e, .arguments = {}, .records = {}, .owners = {}});
            made->records.emplace(3, record{.output = true, .steps = 0, .evaluations = {}});
            return made;
        });
    EXPECT_TRUE(nullary_sut(owner, remaining_steps, std::vector<bool>{}));
}

TEST_F(ExpressionInvokerTest, ItKeepsItsExpressionAlive) {
    const std::weak_ptr<const expression> watched = invoked;
    invoked.reset();
    EXPECT_FALSE(watched.expired());
}

TEST_F(ExpressionInvokerTest, AnAbandonedEvaluationLeavesTheRecordUntouched) {
    EXPECT_CALL(evaluate, evaluate(_, _, _))
        .WillOnce([](std::shared_ptr<const expression>, std::vector<bool>, size_t&) -> std::unique_ptr<evaluation> {
            throw evaluation_failure{.reason = evaluation_failure::reason_t::step_budget_exhausted};
        });
    EXPECT_THROW(sut(owner, remaining_steps, arguments), evaluation_failure);
    EXPECT_TRUE(owner.evaluations.empty());
}
