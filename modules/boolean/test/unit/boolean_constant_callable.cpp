#include <cstddef>
#include <vector>
#include <gtest/gtest.h>
#include "infrastructure/boolean_constant_callable.hpp"

namespace {

struct BooleanConstantCallableTest : public ::testing::Test {
    record owner{.outputs = {}, .steps = 0, .evaluations = {}};
    size_t remaining_steps = 10;

    columns rows(size_t row_count) {
        return columns{.row_count = row_count, .bits = {}};
    }
};

}

TEST_F(BooleanConstantCallableTest, TrueGivesTrue) {
    const boolean_constant_callable sut(true);
    EXPECT_EQ(sut(owner, remaining_steps, rows(1)), bit_column::pack({true}));
}

TEST_F(BooleanConstantCallableTest, FalseGivesFalse) {
    const boolean_constant_callable sut(false);
    EXPECT_EQ(sut(owner, remaining_steps, rows(1)), bit_column::pack({false}));
}

TEST_F(BooleanConstantCallableTest, GivesItsBitOnEveryRow) {
    const boolean_constant_callable sut(true);
    EXPECT_EQ(sut(owner, remaining_steps, rows(4)), bit_column::pack({true, true, true, true}));
}

TEST_F(BooleanConstantCallableTest, GivesFalseOnEveryRowWhenFalse) {
    const boolean_constant_callable sut(false);
    EXPECT_EQ(sut(owner, remaining_steps, rows(3)), bit_column::pack({false, false, false}));
}

TEST_F(BooleanConstantCallableTest, GivesNoBitsOnNoRows) {
    const boolean_constant_callable sut(true);
    EXPECT_EQ(sut(owner, remaining_steps, rows(0)), bit_column::pack({}));
}

TEST_F(BooleanConstantCallableTest, NeitherChargesStepsNorMakesEvaluations) {
    const boolean_constant_callable sut(true);
    sut(owner, remaining_steps, rows(3));
    EXPECT_EQ(remaining_steps, 10u);
    EXPECT_EQ(owner.steps, 0u);
    EXPECT_TRUE(owner.evaluations.empty());
}

TEST_F(BooleanConstantCallableTest, GivesItsBitOnEveryRowAndNoBitPastTheLastAroundEveryWordBoundary) {
    const boolean_constant_callable truth(true);
    const boolean_constant_callable falsity(false);
    for (const size_t row_count : {1, 2, 63, 64, 65, 127, 128, 129, 300}) {
        EXPECT_EQ(truth(owner, remaining_steps, rows(row_count)), bit_column::pack(std::vector<bool>(row_count, true)))
            << row_count;
        EXPECT_EQ(falsity(owner, remaining_steps, rows(row_count)),
                  bit_column::pack(std::vector<bool>(row_count, false)))
            << row_count;
    }
}
