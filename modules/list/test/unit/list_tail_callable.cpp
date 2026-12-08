#include <any>
#include <cstddef>
#include <utility>
#include <gtest/gtest.h>
#include "infrastructure/list_tail_callable.hpp"
#include "value_objects/integer.hpp"
#include "value_objects/integer_list.hpp"

namespace {

struct ListTailCallableTest : public ::testing::Test {
    list_tail_callable sut;
    record owner{.output = {}, .steps = 0, .evaluations = {}};
    size_t remaining_steps = 10;

    integer_list call(integer_list list) {
        const std::any arguments[] = {std::any(std::move(list))};
        return std::any_cast<integer_list>(sut(owner, remaining_steps, arguments));
    }
};

}

TEST_F(ListTailCallableTest, DropsTheFirstInteger) {
    EXPECT_EQ(call(integer_list{integer(4), integer(5), integer(6)}), (integer_list{integer(5), integer(6)}));
}

TEST_F(ListTailCallableTest, KeepsTheEmptyListEmpty) {
    EXPECT_EQ(call(integer_list{}), (integer_list{}));
}

TEST_F(ListTailCallableTest, ChargesNoSteps) {
    call(integer_list{integer(1)});
    EXPECT_EQ(remaining_steps, 10u);
}
