#include <any>
#include <cstddef>
#include <utility>
#include <gtest/gtest.h>
#include "infrastructure/list_append_callable.hpp"
#include "value_objects/integer.hpp"
#include "value_objects/integer_list.hpp"

namespace {

struct ListAppendCallableTest : public ::testing::Test {
    list_append_callable sut;
    record owner{.output = {}, .steps = 0, .evaluations = {}};
    size_t remaining_steps = 10;

    integer_list call(integer_list first, integer_list second) {
        const std::any arguments[] = {std::any(std::move(first)), std::any(std::move(second))};
        return std::any_cast<integer_list>(sut(owner, remaining_steps, arguments));
    }
};

}

TEST_F(ListAppendCallableTest, PutsTheSecondListAfterTheFirst) {
    EXPECT_EQ(call(integer_list{integer(1), integer(2)}, integer_list{integer(3)}), (integer_list{integer(1), integer(2), integer(3)}));
}

TEST_F(ListAppendCallableTest, AppendingTheEmptyListChangesNothing) {
    EXPECT_EQ(call(integer_list{integer(1), integer(2)}, integer_list{}), (integer_list{integer(1), integer(2)}));
}
