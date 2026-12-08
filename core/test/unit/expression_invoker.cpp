#include <any>
#include <memory>
#include <typeindex>
#include <utility>
#include <vector>
#include <gmock/gmock.h>
#include <gtest/gtest.h>
#include "infrastructure/expression_invoker.hpp"
#include "value_objects/evaluation_failure.hpp"
#include "value_objects/type.hpp"

namespace {

using ::testing::_;
using ::testing::NiceMock;

struct MockEvaluate {
    MOCK_METHOD(std::unique_ptr<evaluation>, evaluate,
                (std::shared_ptr<const expression>, std::vector<std::any>, size_t&), (const));
};

// invoked(int, int): its root is node 3.
struct ExpressionInvokerTest : public ::testing::Test {
    NiceMock<MockEvaluate> evaluate;

    type int_type{.content = std::type_index(typeid(int))};
    std::shared_ptr<const expression> invoked = std::make_shared<const expression>(
        expression{.parameter_types = {&int_type, &int_type}, .root = 3, .nodes = {}});
    expression_invoker<NiceMock<MockEvaluate>> sut{evaluate, invoked};

    record owner{.output = {}, .steps = 0, .evaluations = {}};
    size_t remaining_steps = 10;
    std::any arguments[3] = {std::any(4), std::any(9), std::any(99)};

    // An evaluation of `e` whose root gives `output` and that spends two steps.
    void evaluate_to(int output) {
        ON_CALL(evaluate, evaluate(_, _, _))
            .WillByDefault([output](std::shared_ptr<const expression> e, std::vector<std::any> values,
                                    size_t& remaining) {
                remaining -= 2;
                std::unique_ptr<evaluation> made = std::make_unique<evaluation>(
                    evaluation{.expression = e, .arguments = std::move(values), .records = {}});
                made->records.emplace(1, record{.output = std::any(-1), .steps = 0, .evaluations = {}});
                made->records.emplace(e->root, record{.output = std::any(output), .steps = 1, .evaluations = {}});
                return made;
            });
    }
};

}

TEST_F(ExpressionInvokerTest, ItReturnsTheValueOfTheExpressionsRoot) {
    evaluate_to(13);
    EXPECT_EQ(std::any_cast<int>(sut(owner, remaining_steps, arguments)), 13);
}

TEST_F(ExpressionInvokerTest, ItEvaluatesItsExpressionOnOneArgumentPerParameter) {
    EXPECT_CALL(evaluate, evaluate(invoked, _, _))
        .WillOnce([this](std::shared_ptr<const expression> e, std::vector<std::any> values, size_t&) {
            EXPECT_EQ(values.size(), 2u);
            EXPECT_EQ(std::any_cast<int>(values[0]), 4);
            EXPECT_EQ(std::any_cast<int>(values[1]), 9);
            std::unique_ptr<evaluation> made = std::make_unique<evaluation>(
                evaluation{.expression = e, .arguments = std::move(values), .records = {}});
            made->records.emplace(3, record{.output = std::any(0), .steps = 0, .evaluations = {}});
            return made;
        });
    sut(owner, remaining_steps, arguments);
}

TEST_F(ExpressionInvokerTest, ItEvaluatesUnderTheCounterItIsHanded) {
    EXPECT_CALL(evaluate, evaluate(_, _, _))
        .WillOnce([this](std::shared_ptr<const expression> e, std::vector<std::any>, size_t& remaining) {
            EXPECT_EQ(&remaining, &remaining_steps);
            std::unique_ptr<evaluation> made =
                std::make_unique<evaluation>(evaluation{.expression = e, .arguments = {}, .records = {}});
            made->records.emplace(3, record{.output = std::any(0), .steps = 0, .evaluations = {}});
            return made;
        });
    sut(owner, remaining_steps, arguments);
}

TEST_F(ExpressionInvokerTest, TheRecordBeingComputedTakesTheEvaluation) {
    evaluate_to(13);
    sut(owner, remaining_steps, arguments);
    ASSERT_EQ(owner.evaluations.size(), 1u);
    EXPECT_EQ(owner.evaluations[0]->expression, invoked);
    EXPECT_EQ(owner.evaluations[0]->records.size(), 2u);
}

TEST_F(ExpressionInvokerTest, TheEvaluationGoesAfterThoseTheRecordAlreadyHas) {
    owner.evaluations.push_back(
        std::make_unique<evaluation>(evaluation{.expression = nullptr, .arguments = {}, .records = {}}));
    evaluate_to(13);
    sut(owner, remaining_steps, arguments);
    ASSERT_EQ(owner.evaluations.size(), 2u);
    EXPECT_EQ(owner.evaluations[0]->expression, nullptr);
    EXPECT_EQ(owner.evaluations[1]->expression, invoked);
}

TEST_F(ExpressionInvokerTest, ItChargesNoStepsToTheRecordItself) {
    evaluate_to(13);
    sut(owner, remaining_steps, arguments);
    EXPECT_EQ(owner.steps, 0u);
    EXPECT_EQ(remaining_steps, 8u);
}

TEST_F(ExpressionInvokerTest, AnExpressionWithNoParametersIsEvaluatedOnNoArguments) {
    const std::shared_ptr<const expression> nullary =
        std::make_shared<const expression>(expression{.parameter_types = {}, .root = 3, .nodes = {}});
    const expression_invoker<NiceMock<MockEvaluate>> nullary_sut{evaluate, nullary};
    EXPECT_CALL(evaluate, evaluate(nullary, _, _))
        .WillOnce([](std::shared_ptr<const expression> e, std::vector<std::any> values, size_t&) {
            EXPECT_TRUE(values.empty());
            std::unique_ptr<evaluation> made =
                std::make_unique<evaluation>(evaluation{.expression = e, .arguments = {}, .records = {}});
            made->records.emplace(3, record{.output = std::any(5), .steps = 0, .evaluations = {}});
            return made;
        });
    EXPECT_EQ(std::any_cast<int>(nullary_sut(owner, remaining_steps, nullptr)), 5);
}

TEST_F(ExpressionInvokerTest, ItKeepsItsExpressionAlive) {
    const std::weak_ptr<const expression> watched = invoked;
    invoked.reset();
    EXPECT_FALSE(watched.expired());
}

TEST_F(ExpressionInvokerTest, AnAbandonedEvaluationLeavesTheRecordUntouched) {
    EXPECT_CALL(evaluate, evaluate(_, _, _))
        .WillOnce([](std::shared_ptr<const expression>, std::vector<std::any>, size_t&) -> std::unique_ptr<evaluation> {
            throw evaluation_failure{.reason = evaluation_failure::reason_t::step_budget_exhausted};
        });
    EXPECT_THROW(sut(owner, remaining_steps, arguments), evaluation_failure);
    EXPECT_TRUE(owner.evaluations.empty());
}
