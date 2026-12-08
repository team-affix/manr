#include <any>
#include <cstddef>
#include <utility>
#include <gtest/gtest.h>
#include "infrastructure/integer_multiply_callable.hpp"
#include "value_objects/evaluation_failure.hpp"
#include "value_objects/integer.hpp"

namespace {

struct IntegerMultiplyCallableTest : public ::testing::Test {
    integer_multiply_callable sut;
    record owner{.output = {}, .steps = 0, .evaluations = {}};
    size_t remaining_steps = 10;

    std::any call(std::any left, std::any right) {
        const std::any arguments[] = {std::move(left), std::move(right)};
        return sut(owner, remaining_steps, arguments);
    }
};

}


TEST_F(IntegerMultiplyCallableTest, GivesTheProductOfItsTwoArguments) {
    EXPECT_EQ(std::any_cast<integer>(call(std::any(integer(-4)), std::any(integer(3)))), integer(-12));
}

TEST_F(IntegerMultiplyCallableTest, MultipliesPastAnyMachineWordWithoutOverflow) {
    const integer big = integer(1) << 64;
    EXPECT_EQ(std::any_cast<integer>(call(std::any(big), std::any(big))), integer(1) << 128);
}

TEST_F(IntegerMultiplyCallableTest, NeitherChargesStepsNorMakesEvaluations) {
    call(std::any(integer(1)), std::any(integer(2)));
    EXPECT_EQ(remaining_steps, 10u);
    EXPECT_EQ(owner.steps, 0u);
    EXPECT_TRUE(owner.evaluations.empty());
}

TEST_F(IntegerMultiplyCallableTest, AProductPastTheSizeLimitIsRefused) {
    const integer big = integer(1) << (k_integer_max_product_bits / 2);
    EXPECT_THROW(call(std::any(big), std::any(big)), evaluation_failure);
}

TEST_F(IntegerMultiplyCallableTest, AProductByZeroIsZeroWhateverTheOtherFactor) {
    EXPECT_EQ(std::any_cast<integer>(call(std::any(integer(0)), std::any(integer(1) << 5000))), integer(0));
}
