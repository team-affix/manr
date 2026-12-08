#include <any>
#include <cstddef>
#include <utility>
#include <gtest/gtest.h>
#include "infrastructure/integer_modulo_callable.hpp"
#include "value_objects/integer.hpp"

namespace {

struct IntegerModuloCallableTest : public ::testing::Test {
    integer_modulo_callable sut;
    record owner{.output = {}, .steps = 0, .evaluations = {}};
    size_t remaining_steps = 10;

    std::any call(std::any argument0, std::any argument1) {
        const std::any arguments[] = {std::move(argument0), std::move(argument1)};
        return sut(owner, remaining_steps, arguments);
    }
};

}

TEST_F(IntegerModuloCallableTest, GivesTheRemainderOfTheFirstDividedByTheSecond) {
    EXPECT_EQ(std::any_cast<integer>(call(std::any(integer(17)), std::any(integer(5)))), integer(2));
}

TEST_F(IntegerModuloCallableTest, TheRemainderTakesTheSignOfTheFirst) {
    EXPECT_EQ(std::any_cast<integer>(call(std::any(integer(-17)), std::any(integer(5)))), integer(-2));
}

TEST_F(IntegerModuloCallableTest, ARemainderByZeroIsTheFirstItself) {
    EXPECT_EQ(std::any_cast<integer>(call(std::any(integer(7)), std::any(integer(0)))), integer(7));
}
