#include <any>
#include <cstddef>
#include <gtest/gtest.h>
#include "infrastructure/integer_negate_callable.hpp"
#include "value_objects/integer.hpp"

namespace {

struct IntegerNegateCallableTest : public ::testing::Test {
    integer_negate_callable sut;
    record owner{.output = {}, .steps = 0, .evaluations = {}};
    size_t remaining_steps = 10;

    std::any call(integer value) {
        const std::any arguments[] = {std::any(value)};
        return sut(owner, remaining_steps, arguments);
    }
};

}

TEST_F(IntegerNegateCallableTest, GivesTheNegationOfAPositiveInteger) {
    EXPECT_EQ(std::any_cast<integer>(call(integer(7))), integer(-7));
}

TEST_F(IntegerNegateCallableTest, GivesTheNegationOfANegativeInteger) {
    EXPECT_EQ(std::any_cast<integer>(call(integer(-7))), integer(7));
}

TEST_F(IntegerNegateCallableTest, LeavesZeroZero) {
    EXPECT_EQ(std::any_cast<integer>(call(integer(0))), integer(0));
}

TEST_F(IntegerNegateCallableTest, NeitherChargesStepsNorMakesEvaluations) {
    call(integer(1));
    EXPECT_EQ(remaining_steps, 10u);
    EXPECT_EQ(owner.steps, 0u);
    EXPECT_TRUE(owner.evaluations.empty());
}
