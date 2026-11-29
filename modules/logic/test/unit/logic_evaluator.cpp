#include <optional>
#include <gtest/gtest.h>
#include <gmock/gmock.h>
#include "infrastructure/logic_evaluator.hpp"
#include "value_objects/integer.hpp"

using ::testing::Return;

namespace {

struct MockEvaluateConditionAt {
    MOCK_METHOD(std::optional<bool>, evaluate_condition_at, (const expr*, const expr*));
};
struct MockMakeLiteral {
    MOCK_METHOD(const expr*, make_literal, (const integer&));
};

struct LogicEvaluatorTest : ::testing::Test {
    LogicEvaluatorTest() {
        ON_CALL(make_literal, make_literal(integer(0))).WillByDefault(Return(&zero));
        ON_CALL(make_literal, make_literal(integer(1))).WillByDefault(Return(&one));
    }

    ::testing::NiceMock<MockEvaluateConditionAt> evaluate_condition_at;
    ::testing::NiceMock<MockMakeLiteral> make_literal;
    logic_evaluator<MockEvaluateConditionAt, MockMakeLiteral> evaluator{evaluate_condition_at, make_literal};
    const expr zero{expr::functor{.id = 100, .args = {}}};
    const expr one{expr::functor{.id = 101, .args = {}}};
    const expr formula{expr::functor{.id = 1, .args = {}}};
    const expr input{expr::functor{.id = 20, .args = {}}};
};

}

TEST_F(LogicEvaluatorTest, AFormulaThatHoldsIsOne) {
    EXPECT_CALL(evaluate_condition_at, evaluate_condition_at(&formula, &input)).WillOnce(Return(true));
    EXPECT_EQ(evaluator.evaluate_at(&formula, &input), std::optional<const expr*>(&one));
}

TEST_F(LogicEvaluatorTest, AFormulaThatFailsIsZero) {
    EXPECT_CALL(evaluate_condition_at, evaluate_condition_at(&formula, &input)).WillOnce(Return(false));
    EXPECT_EQ(evaluator.evaluate_at(&formula, &input), std::optional<const expr*>(&zero));
}

TEST_F(LogicEvaluatorTest, AFormulaWithoutAnAnswerHasNoValue) {
    EXPECT_CALL(evaluate_condition_at, evaluate_condition_at(&formula, &input)).WillOnce(Return(std::nullopt));
    EXPECT_FALSE(evaluator.evaluate_at(&formula, &input).has_value());
}
