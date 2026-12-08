#include <any>
#include <cstddef>
#include <utility>
#include <gtest/gtest.h>
#include "infrastructure/integer_less_callable.hpp"
#include "value_objects/integer.hpp"

namespace {

struct IntegerLessCallableTest : public ::testing::Test {
    integer_less_callable sut;
    record owner{.output = {}, .steps = 0, .evaluations = {}};
    size_t remaining_steps = 10;

    std::any call(std::any left, std::any right) {
        const std::any arguments[] = {std::move(left), std::move(right)};
        return sut(owner, remaining_steps, arguments);
    }
};

}


TEST_F(IntegerLessCallableTest, IsTrueWhenTheFirstArgumentIsBelowTheSecond) {
    EXPECT_TRUE(std::any_cast<bool>(call(std::any(integer(-2)), std::any(integer(3)))));
}

TEST_F(IntegerLessCallableTest, IsFalseWhenTheArgumentsAreEqual) {
    EXPECT_FALSE(std::any_cast<bool>(call(std::any(integer(3)), std::any(integer(3)))));
}

TEST_F(IntegerLessCallableTest, IsFalseWhenTheFirstArgumentIsAboveTheSecond) {
    EXPECT_FALSE(std::any_cast<bool>(call(std::any(integer(4)), std::any(integer(3)))));
}

TEST_F(IntegerLessCallableTest, NeitherChargesStepsNorMakesEvaluations) {
    call(std::any(integer(1)), std::any(integer(2)));
    EXPECT_EQ(remaining_steps, 10u);
    EXPECT_EQ(owner.steps, 0u);
    EXPECT_TRUE(owner.evaluations.empty());
}
