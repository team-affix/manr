#include <any>
#include <cstddef>
#include <utility>
#include <gtest/gtest.h>
#include "infrastructure/integer_max_callable.hpp"
#include "value_objects/integer.hpp"

namespace {

struct IntegerMaxCallableTest : public ::testing::Test {
    integer_max_callable sut;
    record owner{.output = {}, .steps = 0, .evaluations = {}};
    size_t remaining_steps = 10;

    integer call(integer left, integer right) {
        const std::any arguments[] = {std::any(std::move(left)), std::any(std::move(right))};
        return std::any_cast<integer>(sut(owner, remaining_steps, arguments));
    }
};

}

TEST_F(IntegerMaxCallableTest, GivesTheLargerOfItsTwoArguments) {
    EXPECT_EQ(call(integer(5), integer(-3)), integer(5));
    EXPECT_EQ(call(integer(-3), integer(5)), integer(5));
}

TEST_F(IntegerMaxCallableTest, ChargesNoSteps) {
    call(integer(1), integer(2));
    EXPECT_EQ(remaining_steps, 10u);
}
