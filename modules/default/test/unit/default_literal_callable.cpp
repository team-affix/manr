#include <any>
#include <cstddef>
#include <gtest/gtest.h>
#include "infrastructure/default_literal_callable.hpp"

namespace {

struct DefaultLiteralCallableTest : public ::testing::Test {
    default_literal_callable sut{std::any(37)};

    record owner{.output = {}, .steps = 0, .evaluations = {}};
    size_t remaining_steps = 5;
    std::any arguments[1] = {std::any(1)};
};

}

TEST_F(DefaultLiteralCallableTest, CallingItReturnsTheValueItHolds) {
    EXPECT_EQ(std::any_cast<int>(sut(owner, remaining_steps, arguments)), 37);
}

TEST_F(DefaultLiteralCallableTest, CallingItIgnoresWhatItIsHanded) {
    EXPECT_EQ(std::any_cast<int>(sut(owner, remaining_steps, nullptr)), 37);
}

TEST_F(DefaultLiteralCallableTest, CallingItChargesNoStepAndMakesNoEvaluation) {
    sut(owner, remaining_steps, arguments);
    EXPECT_EQ(remaining_steps, 5u);
    EXPECT_EQ(owner.steps, 0u);
    EXPECT_TRUE(owner.evaluations.empty());
}

TEST_F(DefaultLiteralCallableTest, CallingItTwiceReturnsTheSameValueEachTime) {
    sut(owner, remaining_steps, arguments);
    EXPECT_EQ(std::any_cast<int>(sut(owner, remaining_steps, arguments)), 37);
}
