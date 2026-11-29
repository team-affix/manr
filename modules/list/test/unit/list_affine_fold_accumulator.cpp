#include <vector>
#include <gtest/gtest.h>
#include "infrastructure/list_affine_fold_accumulator.hpp"

namespace {

struct ListAffineFoldAccumulatorTest : ::testing::Test {
    list_affine_fold_accumulator accumulator;
};

}

TEST_F(ListAffineFoldAccumulatorTest, AccumulatingFoldsEverySuffixDownToTheBase) {
    const list_affine_fold digits{.multiplier = 10, .coefficients = {0, 1}, .base = 0};
    EXPECT_EQ(accumulator.accumulate(digits, {1, 2, 3}), (std::vector<integer>{321, 32, 3, 0}));
}

TEST_F(ListAffineFoldAccumulatorTest, TheStepIsAPolynomialOfTheHead) {
    const list_affine_fold squares{.multiplier = 1, .coefficients = {1, 0, 1}, .base = 4};
    EXPECT_EQ(accumulator.accumulate(squares, {2, 3}), (std::vector<integer>{19, 14, 4}));
}

TEST_F(ListAffineFoldAccumulatorTest, TheEmptyListAccumulatesOnlyTheBase) {
    const list_affine_fold fold{.multiplier = 2, .coefficients = {1}, .base = 7};
    EXPECT_EQ(accumulator.accumulate(fold, {}), (std::vector<integer>{7}));
}
