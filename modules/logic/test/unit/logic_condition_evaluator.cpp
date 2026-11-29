#include <cstdint>
#include <optional>
#include <vector>
#include <gtest/gtest.h>
#include <gmock/gmock.h>
#include "infrastructure/logic_condition_evaluator.hpp"

using ::testing::_;
using ::testing::ElementsAre;
using ::testing::Return;

namespace {

struct MockEvaluateInnerConditionAt {
    MOCK_METHOD(std::optional<bool>, evaluate_condition_at, (const expr*, const expr*));
};
struct MockEvaluateConnective {
    MOCK_METHOD(bool, evaluate_connective, (uint32_t, (const std::vector<bool>&)), (const));
};

struct LogicConditionEvaluatorTest : ::testing::Test {
    LogicConditionEvaluatorTest() {
        ON_CALL(evaluate_inner_condition_at, evaluate_condition_at(&holds, &input)).WillByDefault(Return(true));
        ON_CALL(evaluate_inner_condition_at, evaluate_condition_at(&fails, &input)).WillByDefault(Return(false));
        ON_CALL(evaluate_inner_condition_at, evaluate_condition_at(&undecided, &input))
            .WillByDefault(Return(std::nullopt));
    }

    logic_symbols symbols{.conjunction = 1, .disjunction = 2, .exclusion = 3, .negation = 4, .equivalence = 5,
                          .alternative_denial = 6, .joint_denial = 7, .implication = 8, .majority = 9,
                          .multiplexer = 10};
    ::testing::NiceMock<MockEvaluateInnerConditionAt> evaluate_inner_condition_at;
    ::testing::NiceMock<MockEvaluateConnective> evaluate_connective;
    logic_condition_evaluator<MockEvaluateInnerConditionAt, MockEvaluateConnective> evaluator{
        evaluate_inner_condition_at, evaluate_connective, symbols};
    const expr holds{expr::functor{.id = 30, .args = {}}};
    const expr fails{expr::functor{.id = 31, .args = {}}};
    const expr undecided{expr::functor{.id = 32, .args = {}}};
    const expr input{expr::functor{.id = 20, .args = {}}};
};

}

TEST_F(LogicConditionEvaluatorTest, AConnectiveCombinesWhatItsOperandsDecide) {
    const expr conjunction{expr::functor{.id = symbols.conjunction, .args = {&holds, &fails}}};
    EXPECT_CALL(evaluate_connective, evaluate_connective(symbols.conjunction, ElementsAre(true, false)))
        .WillOnce(Return(false));
    EXPECT_EQ(evaluator.evaluate_condition_at(&conjunction, &input), std::optional<bool>(false));
}

TEST_F(LogicConditionEvaluatorTest, NegationAndMajorityAreConnectives) {
    const expr negation{expr::functor{.id = symbols.negation, .args = {&fails}}};
    const expr majority{expr::functor{.id = symbols.majority, .args = {&holds, &fails, &holds}}};
    EXPECT_CALL(evaluate_connective, evaluate_connective(symbols.negation, ElementsAre(false))).WillOnce(Return(true));
    EXPECT_CALL(evaluate_connective, evaluate_connective(symbols.majority, ElementsAre(true, false, true)))
        .WillOnce(Return(true));
    EXPECT_EQ(evaluator.evaluate_condition_at(&negation, &input), std::optional<bool>(true));
    EXPECT_EQ(evaluator.evaluate_condition_at(&majority, &input), std::optional<bool>(true));
}

TEST_F(LogicConditionEvaluatorTest, ConnectivesNest) {
    const expr negation{expr::functor{.id = symbols.negation, .args = {&fails}}};
    const expr disjunction{expr::functor{.id = symbols.disjunction, .args = {&negation, &fails}}};
    EXPECT_CALL(evaluate_connective, evaluate_connective(symbols.negation, ElementsAre(false))).WillOnce(Return(true));
    EXPECT_CALL(evaluate_connective, evaluate_connective(symbols.disjunction, ElementsAre(true, false)))
        .WillOnce(Return(true));
    EXPECT_EQ(evaluator.evaluate_condition_at(&disjunction, &input), std::optional<bool>(true));
}

TEST_F(LogicConditionEvaluatorTest, AMultiplexerDecidesOnlyTheBranchItsSelectorPicks) {
    const expr multiplexer{expr::functor{.id = symbols.multiplexer, .args = {&fails, &undecided, &holds}}};
    EXPECT_CALL(evaluate_connective, evaluate_connective(_, _)).Times(0);
    EXPECT_EQ(evaluator.evaluate_condition_at(&multiplexer, &input), std::optional<bool>(true));
}

TEST_F(LogicConditionEvaluatorTest, AnUndecidedOperandLeavesNoAnswer) {
    const expr exclusion{expr::functor{.id = symbols.exclusion, .args = {&holds, &undecided}}};
    EXPECT_FALSE(evaluator.evaluate_condition_at(&exclusion, &input).has_value());
}

TEST_F(LogicConditionEvaluatorTest, EveryOtherConditionGoesToTheInnerDomain) {
    const expr other{expr::functor{.id = 40, .args = {&holds}}};
    EXPECT_CALL(evaluate_inner_condition_at, evaluate_condition_at(&other, &input)).WillOnce(Return(true));
    EXPECT_EQ(evaluator.evaluate_condition_at(&other, &input), std::optional<bool>(true));
}

TEST_F(LogicConditionEvaluatorTest, AConnectiveOfTheWrongArityGoesToTheInnerDomain) {
    const expr conjunction{expr::functor{.id = symbols.conjunction, .args = {&holds}}};
    EXPECT_CALL(evaluate_inner_condition_at, evaluate_condition_at(&conjunction, &input)).WillOnce(Return(std::nullopt));
    EXPECT_FALSE(evaluator.evaluate_condition_at(&conjunction, &input).has_value());
}

TEST_F(LogicConditionEvaluatorTest, AHoleHasNoAnswer) {
    const expr hole{expr::var{.index = 0}};
    EXPECT_FALSE(evaluator.evaluate_condition_at(&hole, &input).has_value());
}
