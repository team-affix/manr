#include <gtest/gtest.h>
#include "infrastructure/list_sum_fold_evaluator.hpp"

namespace {

struct ListSumFoldEvaluatorTest : ::testing::Test {
    list_sum_fold_evaluator evaluator;
    list_sum_fold fold{.terms = {{1, 10}, {2, 20}}, .base = 3};
};

}

TEST_F(ListSumFoldEvaluatorTest, SumsAListWithItsFold) {
    EXPECT_EQ(evaluator.evaluate(fold, {1, 2, 2}), integer(53));
}

TEST_F(ListSumFoldEvaluatorTest, TheEmptyListIsTheBase) {
    EXPECT_EQ(evaluator.evaluate(fold, {}), integer(3));
}
