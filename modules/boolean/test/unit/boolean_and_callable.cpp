#include <cstddef>
#include <random>
#include <vector>
#include <gtest/gtest.h>
#include "infrastructure/boolean_and_callable.hpp"

namespace {

struct BooleanAndCallableTest : public ::testing::Test {
    boolean_and_callable sut;
    record owner{.outputs = {}, .steps = 0, .evaluations = {}};
    size_t remaining_steps = 10;

    bit_column call(std::vector<bool> left, std::vector<bool> right) {
        const size_t row_count = left.size();
        const columns arguments{.row_count = row_count, .bits = {bit_column::pack(left), bit_column::pack(right)}};
        return sut(owner, remaining_steps, arguments);
    }
};

}


TEST_F(BooleanAndCallableTest, IsTrueOnlyWhenBothArgumentsAreTrue) {
    EXPECT_EQ(call({true}, {true}), bit_column::pack({true}));
    EXPECT_EQ(call({true}, {false}), bit_column::pack({false}));
    EXPECT_EQ(call({false}, {true}), bit_column::pack({false}));
    EXPECT_EQ(call({false}, {false}), bit_column::pack({false}));
}

TEST_F(BooleanAndCallableTest, ComputesEveryRowFromThatRowsArgumentsAlone) {
    const bit_column given = call({true, true, false, false}, {true, false, true, false});
    const bit_column expected = bit_column::pack({true, false, false, false});
    EXPECT_EQ(given, expected);
}

TEST_F(BooleanAndCallableTest, GivesOneBitPerRow) {
    EXPECT_EQ(call({true, false, true, false, true}, {false, false, true, true, true}).row_count, 5u);
}

TEST_F(BooleanAndCallableTest, GivesNoBitsOnNoRows) {
    EXPECT_EQ(call({}, {}), bit_column::pack({}));
}

TEST_F(BooleanAndCallableTest, NeitherChargesStepsNorMakesEvaluations) {
    call({true, false, true}, {false, false, true});
    EXPECT_EQ(remaining_steps, 10u);
    EXPECT_EQ(owner.steps, 0u);
    EXPECT_TRUE(owner.evaluations.empty());
}

// Equality with the packed row-by-row result also checks that no bit past the last row is set.
TEST_F(BooleanAndCallableTest, GivesTheRowByRowResultOnRowCountsAroundEveryWordBoundary) {
    std::mt19937_64 random(3);
    for (const size_t row_count : {1, 2, 63, 64, 65, 127, 128, 129, 300}) {
        std::vector<bool> left(row_count);
        std::vector<bool> right(row_count);
        std::vector<bool> expected(row_count);
        for (size_t row = 0; row < row_count; ++row) {
            left[row] = (random() & 1) == 1;
            right[row] = (random() & 1) == 1;
            expected[row] = left[row] && right[row];
        }
        EXPECT_EQ(call(left, right), bit_column::pack(expected)) << row_count;
    }
}
