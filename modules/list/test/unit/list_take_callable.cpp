#include <any>
#include <cstddef>
#include <utility>
#include <gtest/gtest.h>
#include "infrastructure/list_take_callable.hpp"
#include "value_objects/integer.hpp"
#include "value_objects/integer_list.hpp"

namespace {

struct ListTakeCallableTest : public ::testing::Test {
    list_take_callable sut;
    record owner{.output = {}, .steps = 0, .evaluations = {}};
    size_t remaining_steps = 10;

    integer_list call(integer first, integer_list second) {
        const std::any arguments[] = {std::any(std::move(first)), std::any(std::move(second))};
        return std::any_cast<integer_list>(sut(owner, remaining_steps, arguments));
    }
};

}

TEST_F(ListTakeCallableTest, KeepsTheFirstIntegers) {
    EXPECT_EQ(call(integer(2), integer_list{integer(4), integer(5), integer(6)}), (integer_list{integer(4), integer(5)}));
}

TEST_F(ListTakeCallableTest, KeepsAllWhenTheCountExceedsTheLength) {
    EXPECT_EQ(call(integer(9), integer_list{integer(4), integer(5)}), (integer_list{integer(4), integer(5)}));
}

TEST_F(ListTakeCallableTest, KeepsNoneForANegativeCount) {
    EXPECT_EQ(call(integer(-1), integer_list{integer(4), integer(5)}), (integer_list{}));
}
