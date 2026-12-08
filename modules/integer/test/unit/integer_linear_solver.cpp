#include <optional>
#include <vector>
#include <gtest/gtest.h>
#include "infrastructure/integer_linear_solver.hpp"

namespace {

using rational = integer_linear_solver::rational;

struct IntegerLinearSolverTest : public ::testing::Test {
    integer_linear_solver sut;
};

}

TEST_F(IntegerLinearSolverTest, ADeterminedSystemGivesItsUniqueSolution) {
    // x + y = 3, x - y = 1
    const std::optional<std::vector<rational>> solved = sut.solve_linear({{1, 1, 3}, {1, -1, 1}});
    ASSERT_TRUE(solved.has_value());
    EXPECT_EQ(solved.value(), (std::vector<rational>{2, 1}));
}

TEST_F(IntegerLinearSolverTest, ASolutionIsExactOverTheRationals) {
    // 2x = 1
    const std::optional<std::vector<rational>> solved = sut.solve_linear({{2, 1}});
    ASSERT_TRUE(solved.has_value());
    EXPECT_EQ(solved.value(), (std::vector<rational>{rational(1, 2)}));
}

TEST_F(IntegerLinearSolverTest, AZeroInThePivotPlaceIsSwappedForALaterRow) {
    // y = 2, x = 3
    const std::optional<std::vector<rational>> solved = sut.solve_linear({{0, 1, 2}, {1, 0, 3}});
    ASSERT_TRUE(solved.has_value());
    EXPECT_EQ(solved.value(), (std::vector<rational>{3, 2}));
}

TEST_F(IntegerLinearSolverTest, AnUnderdeterminedSystemLeavesItsFreeUnknownsZero) {
    // x + y = 3
    const std::optional<std::vector<rational>> solved = sut.solve_linear({{1, 1, 3}});
    ASSERT_TRUE(solved.has_value());
    EXPECT_EQ(solved.value(), (std::vector<rational>{3, 0}));
}

TEST_F(IntegerLinearSolverTest, AnUnknownNoEquationMentionsIsZero) {
    // y = 5
    const std::optional<std::vector<rational>> solved = sut.solve_linear({{0, 1, 5}});
    ASSERT_TRUE(solved.has_value());
    EXPECT_EQ(solved.value(), (std::vector<rational>{0, 5}));
}

TEST_F(IntegerLinearSolverTest, ConsistentRedundantEquationsStillGiveTheSolution) {
    // x = 1, x = 1, 2x = 2
    const std::optional<std::vector<rational>> solved = sut.solve_linear({{1, 1}, {1, 1}, {2, 2}});
    ASSERT_TRUE(solved.has_value());
    EXPECT_EQ(solved.value(), (std::vector<rational>{1}));
}

TEST_F(IntegerLinearSolverTest, AnInconsistentSystemGivesNothing) {
    // x = 1, x = 2
    EXPECT_FALSE(sut.solve_linear({{1, 1}, {1, 2}}).has_value());
}

TEST_F(IntegerLinearSolverTest, AnInconsistentUnderdeterminedSystemGivesNothing) {
    // x + y = 1, 2x + 2y = 3
    EXPECT_FALSE(sut.solve_linear({{1, 1, 1}, {2, 2, 3}}).has_value());
}

TEST_F(IntegerLinearSolverTest, NoEquationsGiveTheEmptySolution) {
    const std::optional<std::vector<rational>> solved = sut.solve_linear({});
    ASSERT_TRUE(solved.has_value());
    EXPECT_TRUE(solved.value().empty());
}
