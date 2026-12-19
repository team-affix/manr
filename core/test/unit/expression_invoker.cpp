#include <memory>
#include <utility>
#include <vector>
#include <gmock/gmock.h>
#include <gtest/gtest.h>
#include "infrastructure/expression_invoker.hpp"
#include "value_objects/bit_column.hpp"
#include "value_objects/evaluation_failure.hpp"

namespace {

using ::testing::_;
using ::testing::NiceMock;

struct MockEvaluate {
    MOCK_METHOD(std::unique_ptr<evaluation>, evaluate, (std::shared_ptr<const expression>, columns, size_t&),
                (const));
};

// invoked(x0, x1): its first root is node 3, its second node 4. `arguments` is three rows that differ.
struct ExpressionInvokerTest : public ::testing::Test {
    NiceMock<MockEvaluate> evaluate;

    std::shared_ptr<const expression> invoked =
        std::make_shared<const expression>(expression{.parameter_count = 2, .roots = {3, 4}, .nodes = {}});
    expression_invoker<NiceMock<MockEvaluate>> sut{evaluate, invoked};

    record owner{.outputs = {}, .steps = 0, .evaluations = {}};
    size_t remaining_steps = 10;
    columns arguments{.row_count = 3,
                      .bits = {bit_column::pack({true, false, false}), bit_column::pack({false, false, true})}};

    // An evaluation whose first root gives `outputs`, whose second root and node 1 give the opposite on every row,
    // and that spends two steps.
    void evaluate_to(std::vector<bool> outputs) {
        ON_CALL(evaluate, evaluate(_, _, _))
            .WillByDefault([outputs](std::shared_ptr<const expression> e, columns values, size_t& remaining) {
                remaining -= 2;
                std::vector<bool> opposite = outputs;
                opposite.flip();
                std::unique_ptr<evaluation> made = std::make_unique<evaluation>(
                    evaluation{.expression = e, .arguments = std::move(values), .records = {}, .owners = {}});
                made->records.emplace(1, record{.outputs = bit_column::pack(opposite), .steps = 0, .evaluations = {}});
                made->records.emplace(e->roots[0],
                                      record{.outputs = bit_column::pack(outputs), .steps = 1, .evaluations = {}});
                made->records.emplace(e->roots[1],
                                      record{.outputs = bit_column::pack(opposite), .steps = 1, .evaluations = {}});
                return made;
            });
    }
};

}

TEST_F(ExpressionInvokerTest, ItReturnsTheBitsOfTheExpressionsFirstRootOnEveryRow) {
    evaluate_to({true, false, true});
    EXPECT_EQ(sut(owner, remaining_steps, arguments), bit_column::pack({true, false, true}));
    evaluate_to({false, false, true});
    EXPECT_EQ(sut(owner, remaining_steps, arguments), bit_column::pack({false, false, true}));
}

TEST_F(ExpressionInvokerTest, ItEvaluatesItsExpressionOnTheArguments) {
    EXPECT_CALL(evaluate, evaluate(invoked, arguments, _))
        .WillOnce([](std::shared_ptr<const expression> e, columns values, size_t&) {
            std::unique_ptr<evaluation> made = std::make_unique<evaluation>(
                evaluation{.expression = e, .arguments = std::move(values), .records = {}, .owners = {}});
            made->records.emplace(3, record{.outputs = bit_column::pack({false, true, true}),
                                            .steps = 0, .evaluations = {}});
            return made;
        });
    sut(owner, remaining_steps, arguments);
}

TEST_F(ExpressionInvokerTest, ItPassesThroughWhateverRowCountItIsHanded) {
    const columns fewer{.row_count = 1, .bits = {bit_column::pack({true}), bit_column::pack({true})}};
    EXPECT_CALL(evaluate, evaluate(invoked, fewer, _))
        .WillOnce([](std::shared_ptr<const expression> e, columns values, size_t&) {
            std::unique_ptr<evaluation> made = std::make_unique<evaluation>(
                evaluation{.expression = e, .arguments = std::move(values), .records = {}, .owners = {}});
            made->records.emplace(3, record{.outputs = bit_column::pack({true}), .steps = 0, .evaluations = {}});
            return made;
        });
    EXPECT_EQ(sut(owner, remaining_steps, fewer), bit_column::pack({true}));
    ASSERT_EQ(owner.evaluations.size(), 1u);
    EXPECT_EQ(owner.evaluations[0]->arguments.row_count, 1u);
}

TEST_F(ExpressionInvokerTest, ItEvaluatesUnderTheCounterItIsHanded) {
    EXPECT_CALL(evaluate, evaluate(_, _, _))
        .WillOnce([this](std::shared_ptr<const expression> e, columns, size_t& remaining) {
            EXPECT_EQ(&remaining, &remaining_steps);
            std::unique_ptr<evaluation> made = std::make_unique<evaluation>(
                evaluation{.expression = e, .arguments = {}, .records = {}, .owners = {}});
            made->records.emplace(3, record{.outputs = bit_column::pack({false, false, false}),
                                            .steps = 0, .evaluations = {}});
            return made;
        });
    sut(owner, remaining_steps, arguments);
}

TEST_F(ExpressionInvokerTest, TheRecordBeingComputedTakesTheEvaluation) {
    evaluate_to({true, false, true});
    sut(owner, remaining_steps, arguments);
    ASSERT_EQ(owner.evaluations.size(), 1u);
    EXPECT_EQ(owner.evaluations[0]->expression, invoked);
    EXPECT_EQ(owner.evaluations[0]->arguments, arguments);
    EXPECT_EQ(owner.evaluations[0]->records.size(), 3u);
}

TEST_F(ExpressionInvokerTest, TheEvaluationGoesAfterThoseTheRecordAlreadyHas) {
    owner.evaluations.push_back(std::make_unique<evaluation>(
        evaluation{.expression = nullptr, .arguments = {}, .records = {}, .owners = {}}));
    evaluate_to({true, false, true});
    sut(owner, remaining_steps, arguments);
    ASSERT_EQ(owner.evaluations.size(), 2u);
    EXPECT_EQ(owner.evaluations[0]->expression, nullptr);
    EXPECT_EQ(owner.evaluations[1]->expression, invoked);
}

TEST_F(ExpressionInvokerTest, ItChargesNoStepsToTheRecordItself) {
    evaluate_to({true, false, true});
    sut(owner, remaining_steps, arguments);
    EXPECT_EQ(owner.steps, 0u);
    EXPECT_EQ(remaining_steps, 8u);
}

TEST_F(ExpressionInvokerTest, AnExpressionWithNoParametersIsEvaluatedOnNoColumnsButEveryRow) {
    const std::shared_ptr<const expression> nullary =
        std::make_shared<const expression>(expression{.parameter_count = 0, .roots = {3}, .nodes = {}});
    const expression_invoker<NiceMock<MockEvaluate>> nullary_sut{evaluate, nullary};
    const columns no_arguments{.row_count = 4, .bits = {}};
    EXPECT_CALL(evaluate, evaluate(nullary, no_arguments, _))
        .WillOnce([](std::shared_ptr<const expression> e, columns values, size_t&) {
            std::unique_ptr<evaluation> made = std::make_unique<evaluation>(
                evaluation{.expression = e, .arguments = std::move(values), .records = {}, .owners = {}});
            made->records.emplace(3, record{.outputs = bit_column::pack({true, true, true, true}),
                                            .steps = 0, .evaluations = {}});
            return made;
        });
    EXPECT_EQ(nullary_sut(owner, remaining_steps, no_arguments), bit_column::pack({true, true, true, true}));
}

TEST_F(ExpressionInvokerTest, ItKeepsItsExpressionAlive) {
    const std::weak_ptr<const expression> watched = invoked;
    invoked.reset();
    EXPECT_FALSE(watched.expired());
}

TEST_F(ExpressionInvokerTest, AnAbandonedEvaluationLeavesTheRecordUntouched) {
    EXPECT_CALL(evaluate, evaluate(_, _, _))
        .WillOnce([](std::shared_ptr<const expression>, columns, size_t&) -> std::unique_ptr<evaluation> {
            throw evaluation_failure{.reason = evaluation_failure::reason_t::step_budget_exhausted};
        });
    EXPECT_THROW(sut(owner, remaining_steps, arguments), evaluation_failure);
    EXPECT_TRUE(owner.evaluations.empty());
}
