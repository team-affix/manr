#include <gtest/gtest.h>
#include "value_objects/position.hpp"

TEST(PositionTest, PositionsWithTheSameStepsAreEqual) {
    EXPECT_EQ((position{.steps = {0, 1}}), (position{.steps = {0, 1}}));
}

TEST(PositionTest, StepOrderMatters) {
    EXPECT_NE((position{.steps = {0, 1}}), (position{.steps = {1, 0}}));
}

TEST(PositionTest, TheRootDiffersFromItsFirstChild) {
    EXPECT_NE((position{.steps = {}}), (position{.steps = {0}}));
}
