#include <any>
#include <cstddef>
#include <utility>
#include <gtest/gtest.h>
#include "infrastructure/list_sort_callable.hpp"
#include "value_objects/integer.hpp"
#include "value_objects/integer_list.hpp"

namespace {

struct ListSortCallableTest : public ::testing::Test {
    list_sort_callable sut;
    record owner{.output = {}, .steps = 0, .evaluations = {}};
    size_t remaining_steps = 10;

    integer_list call(integer_list list) {
        const std::any arguments[] = {std::any(std::move(list))};
        return std::any_cast<integer_list>(sut(owner, remaining_steps, arguments));
    }
};

}

TEST_F(ListSortCallableTest, OrdersTheIntegersAscending) {
    EXPECT_EQ(call(integer_list{integer(3), integer(-1), integer(2), integer(-1)}), (integer_list{integer(-1), integer(-1), integer(2), integer(3)}));
}

TEST_F(ListSortCallableTest, KeepsTheEmptyListEmpty) {
    EXPECT_EQ(call(integer_list{}), (integer_list{}));
}

TEST_F(ListSortCallableTest, ChargesNoSteps) {
    call(integer_list{integer(1)});
    EXPECT_EQ(remaining_steps, 10u);
}
