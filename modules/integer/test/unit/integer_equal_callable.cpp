#include <any>
#include <cstddef>
#include <utility>
#include <gtest/gtest.h>
#include "infrastructure/integer_equal_callable.hpp"
#include "value_objects/integer.hpp"

namespace {

struct IntegerEqualCallableTest : public ::testing::Test {
    integer_equal_callable sut;
    record owner{.output = {}, .steps = 0, .evaluations = {}};
    size_t remaining_steps = 10;

    std::any call(std::any left, std::any right) {
        const std::any arguments[] = {std::move(left), std::move(right)};
        return sut(owner, remaining_steps, arguments);
    }
};

}


TEST_F(IntegerEqualCallableTest, IsTrueForEqualIntegers) {
    EXPECT_TRUE(std::any_cast<bool>(call(std::any(integer(7)), std::any(integer(7)))));
}

TEST_F(IntegerEqualCallableTest, IsFalseForDifferentIntegers) {
    EXPECT_FALSE(std::any_cast<bool>(call(std::any(integer(7)), std::any(integer(-7)))));
}

TEST_F(IntegerEqualCallableTest, ComparesIntegersPastAnyMachineWord) {
    const integer big = integer(1) << 100;
    EXPECT_FALSE(std::any_cast<bool>(call(std::any(big), std::any(integer(big + 1)))));
}

TEST_F(IntegerEqualCallableTest, NeitherChargesStepsNorMakesEvaluations) {
    call(std::any(integer(1)), std::any(integer(2)));
    EXPECT_EQ(remaining_steps, 10u);
    EXPECT_EQ(owner.steps, 0u);
    EXPECT_TRUE(owner.evaluations.empty());
}
