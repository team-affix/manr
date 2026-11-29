#include <cstdint>
#include <gtest/gtest.h>
#include <gmock/gmock.h>
#include "infrastructure/logic_connective_evaluator.hpp"

namespace {

struct LogicConnectiveEvaluatorTest : ::testing::Test {
    logic_symbols symbols{.conjunction = 1, .disjunction = 2, .exclusion = 3, .negation = 4, .equivalence = 5,
                          .alternative_denial = 6, .joint_denial = 7, .implication = 8, .majority = 9,
                          .multiplexer = 10};
    logic_connective_evaluator evaluator{symbols};
};

}

TEST_F(LogicConnectiveEvaluatorTest, NegationFlipsItsOperand) {
    EXPECT_FALSE(evaluator.evaluate_connective(symbols.negation, {true}));
    EXPECT_TRUE(evaluator.evaluate_connective(symbols.negation, {false}));
}

TEST_F(LogicConnectiveEvaluatorTest, ConjunctionHoldsOnlyWhereBothHold) {
    EXPECT_TRUE(evaluator.evaluate_connective(symbols.conjunction, {true, true}));
    EXPECT_FALSE(evaluator.evaluate_connective(symbols.conjunction, {true, false}));
}

TEST_F(LogicConnectiveEvaluatorTest, DisjunctionHoldsWhereEitherHolds) {
    EXPECT_TRUE(evaluator.evaluate_connective(symbols.disjunction, {false, true}));
    EXPECT_FALSE(evaluator.evaluate_connective(symbols.disjunction, {false, false}));
}

TEST_F(LogicConnectiveEvaluatorTest, ExclusionHoldsWhereTheOperandsDiffer) {
    EXPECT_TRUE(evaluator.evaluate_connective(symbols.exclusion, {true, false}));
    EXPECT_FALSE(evaluator.evaluate_connective(symbols.exclusion, {true, true}));
}

TEST_F(LogicConnectiveEvaluatorTest, EquivalenceHoldsWhereTheOperandsAgree) {
    EXPECT_TRUE(evaluator.evaluate_connective(symbols.equivalence, {false, false}));
    EXPECT_FALSE(evaluator.evaluate_connective(symbols.equivalence, {false, true}));
}

TEST_F(LogicConnectiveEvaluatorTest, AlternativeDenialFailsOnlyWhereBothHold) {
    EXPECT_FALSE(evaluator.evaluate_connective(symbols.alternative_denial, {true, true}));
    EXPECT_TRUE(evaluator.evaluate_connective(symbols.alternative_denial, {true, false}));
}

TEST_F(LogicConnectiveEvaluatorTest, JointDenialHoldsOnlyWhereNeitherHolds) {
    EXPECT_TRUE(evaluator.evaluate_connective(symbols.joint_denial, {false, false}));
    EXPECT_FALSE(evaluator.evaluate_connective(symbols.joint_denial, {false, true}));
}

TEST_F(LogicConnectiveEvaluatorTest, ImplicationFailsOnlyFromTrueToFalse) {
    EXPECT_FALSE(evaluator.evaluate_connective(symbols.implication, {true, false}));
    EXPECT_TRUE(evaluator.evaluate_connective(symbols.implication, {false, true}));
    EXPECT_TRUE(evaluator.evaluate_connective(symbols.implication, {false, false}));
}

TEST_F(LogicConnectiveEvaluatorTest, MajorityHoldsWhereTwoOfThreeHold) {
    EXPECT_TRUE(evaluator.evaluate_connective(symbols.majority, {true, false, true}));
    EXPECT_FALSE(evaluator.evaluate_connective(symbols.majority, {false, false, true}));
}

TEST_F(LogicConnectiveEvaluatorTest, MultiplexerTakesTheBranchItsSelectorPicks) {
    EXPECT_TRUE(evaluator.evaluate_connective(symbols.multiplexer, {true, true, false}));
    EXPECT_FALSE(evaluator.evaluate_connective(symbols.multiplexer, {false, true, false}));
}
