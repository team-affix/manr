#include <any>
#include <cstddef>
#include <utility>
#include <gtest/gtest.h>
#include "infrastructure/integer_divide_callable.hpp"
#include "value_objects/integer.hpp"

namespace {

struct IntegerDivideCallableTest : public ::testing::Test {
    integer_divide_callable sut;
    record owner{.output = {}, .steps = 0, .evaluations = {}};
    size_t remaining_steps = 10;

    std::any call(std::any argument0, std::any argument1) {
        const std::any arguments[] = {std::move(argument0), std::move(argument1)};
        return sut(owner, remaining_steps, arguments);
    }
};

}

TEST_F(IntegerDivideCallableTest, GivesTheQuotientRoundedTowardZero) {
    EXPECT_EQ(std::any_cast<integer>(call(std::any(integer(17)), std::any(integer(5)))), integer(3));
    EXPECT_EQ(std::any_cast<integer>(call(std::any(integer(-17)), std::any(integer(5)))), integer(-3));
}

TEST_F(IntegerDivideCallableTest, AQuotientByZeroIsZero) {
    EXPECT_EQ(std::any_cast<integer>(call(std::any(integer(7)), std::any(integer(0)))), integer(0));
}
