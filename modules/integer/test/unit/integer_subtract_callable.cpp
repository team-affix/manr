#include <any>
#include <cstddef>
#include <utility>
#include <gtest/gtest.h>
#include "infrastructure/integer_subtract_callable.hpp"
#include "value_objects/integer.hpp"

namespace {

struct IntegerSubtractCallableTest : public ::testing::Test {
    integer_subtract_callable sut;
    record owner{.output = {}, .steps = 0, .evaluations = {}};
    size_t remaining_steps = 10;

    std::any call(std::any left, std::any right) {
        const std::any arguments[] = {std::move(left), std::move(right)};
        return sut(owner, remaining_steps, arguments);
    }
};

}


TEST_F(IntegerSubtractCallableTest, GivesTheFirstArgumentMinusTheSecond) {
    EXPECT_EQ(std::any_cast<integer>(call(std::any(integer(2)), std::any(integer(5)))), integer(-3));
}

TEST_F(IntegerSubtractCallableTest, SubtractsPastAnyMachineWordWithoutOverflow) {
    const integer big = integer(1) << 100;
    EXPECT_EQ(std::any_cast<integer>(call(std::any(integer(-big)), std::any(big))), -(integer(1) << 101));
}

TEST_F(IntegerSubtractCallableTest, NeitherChargesStepsNorMakesEvaluations) {
    call(std::any(integer(1)), std::any(integer(2)));
    EXPECT_EQ(remaining_steps, 10u);
    EXPECT_EQ(owner.steps, 0u);
    EXPECT_TRUE(owner.evaluations.empty());
}
