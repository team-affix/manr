#include <cstddef>
#include <random>
#include <vector>
#include <gtest/gtest.h>
#include "infrastructure/boolean_not_callable.hpp"

namespace {

struct BooleanNotCallableTest : public ::testing::Test {
    boolean_not_callable sut;
    record owner{.outputs = {}, .steps = 0, .evaluations = {}};
    size_t remaining_steps = 10;

    bit_column call(std::vector<bool> argument) {
        const size_t row_count = argument.size();
        return sut(owner, remaining_steps, columns{.row_count = row_count, .bits = {bit_column::pack(argument)}});
    }
};

}

TEST_F(BooleanNotCallableTest, TurnsTrueIntoFalse) {
    EXPECT_EQ(call({true}), bit_column::pack({false}));
}

TEST_F(BooleanNotCallableTest, TurnsFalseIntoTrue) {
    EXPECT_EQ(call({false}), bit_column::pack({true}));
}

TEST_F(BooleanNotCallableTest, ComputesEveryRowFromThatRowsArgumentAlone) {
    EXPECT_EQ(call({true, false, false, true, false}), bit_column::pack({false, true, true, false, true}));
}

TEST_F(BooleanNotCallableTest, GivesNoBitsOnNoRows) {
    EXPECT_EQ(call({}), bit_column::pack({}));
}

TEST_F(BooleanNotCallableTest, NeitherChargesStepsNorMakesEvaluations) {
    call({true, false, true});
    EXPECT_EQ(remaining_steps, 10u);
    EXPECT_EQ(owner.steps, 0u);
    EXPECT_TRUE(owner.evaluations.empty());
}

// Negation flips the unused bits of the last word too; equality with the packed result checks they are cleared again.
TEST_F(BooleanNotCallableTest, GivesTheRowByRowResultOnRowCountsAroundEveryWordBoundary) {
    std::mt19937_64 random(5);
    for (const size_t row_count : {1, 2, 63, 64, 65, 127, 128, 129, 300}) {
        std::vector<bool> argument(row_count);
        std::vector<bool> expected(row_count);
        for (size_t row = 0; row < row_count; ++row) {
            argument[row] = (random() & 1) == 1;
            expected[row] = !argument[row];
        }
        EXPECT_EQ(call(argument), bit_column::pack(expected)) << row_count;
    }
}

TEST_F(BooleanNotCallableTest, LeavesEveryBitPastTheLastRowClearWhenEveryRowIsFalse) {
    for (const size_t row_count : {1, 63, 65, 129}) {
        const bit_column given = call(std::vector<bool>(row_count, false));
        EXPECT_EQ(given, bit_column::fill(row_count, true)) << row_count;
    }
}
