#include <gtest/gtest.h>
#include "infrastructure/list_factor_fold_evaluator.hpp"

namespace {

struct ListFactorFoldEvaluatorTest : ::testing::Test {
    list_factor_fold_evaluator evaluator;
    list_factor_fold fold{.factors = {{1, 10}, {2, -2}, {3, 0}}, .base = 3};
};

}

TEST_F(ListFactorFoldEvaluatorTest, MultipliesTheBaseByTheFactorOfEveryElement) {
    EXPECT_EQ(evaluator.evaluate(fold, {1, 2, 2}), integer(120));
}

TEST_F(ListFactorFoldEvaluatorTest, TheEmptyListIsTheBase) {
    EXPECT_EQ(evaluator.evaluate(fold, {}), integer(3));
}

TEST_F(ListFactorFoldEvaluatorTest, AZeroFactorZeroesTheProduct) {
    EXPECT_EQ(evaluator.evaluate(fold, {1, 3, 2}), integer(0));
}
