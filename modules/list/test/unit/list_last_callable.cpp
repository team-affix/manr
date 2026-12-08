#include <any>
#include <cstddef>
#include <utility>
#include <gtest/gtest.h>
#include "infrastructure/list_last_callable.hpp"
#include "value_objects/integer.hpp"
#include "value_objects/integer_list.hpp"

namespace {

struct ListLastCallableTest : public ::testing::Test {
    list_last_callable sut;
    record owner{.output = {}, .steps = 0, .evaluations = {}};
    size_t remaining_steps = 10;

    integer call(integer_list list) {
        const std::any arguments[] = {std::any(std::move(list))};
        return std::any_cast<integer>(sut(owner, remaining_steps, arguments));
    }
};

}

TEST_F(ListLastCallableTest, GivesTheLastInteger) {
    EXPECT_EQ(call(integer_list{integer(4), integer(5), integer(6)}), integer(6));
}

TEST_F(ListLastCallableTest, GivesZeroForTheEmptyList) {
    EXPECT_EQ(call(integer_list{}), integer(0));
}

TEST_F(ListLastCallableTest, ChargesNoSteps) {
    call(integer_list{integer(1)});
    EXPECT_EQ(remaining_steps, 10u);
}
