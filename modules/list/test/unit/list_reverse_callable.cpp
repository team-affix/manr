#include <any>
#include <cstddef>
#include <utility>
#include <gtest/gtest.h>
#include "infrastructure/list_reverse_callable.hpp"
#include "value_objects/integer_list.hpp"

namespace {

struct ListReverseCallableTest : public ::testing::Test {
    list_reverse_callable sut;
    record owner{.output = {}, .steps = 0, .evaluations = {}};
    size_t remaining_steps = 10;

    integer_list call(integer_list list) {
        const std::any arguments[] = {std::any(std::move(list))};
        return std::any_cast<integer_list>(sut(owner, remaining_steps, arguments));
    }
};

}

TEST_F(ListReverseCallableTest, GivesTheIntegersInReverseOrder) {
    EXPECT_EQ(call({integer(1), integer(2), integer(3)}), (integer_list{integer(3), integer(2), integer(1)}));
}

TEST_F(ListReverseCallableTest, TheEmptyListStaysEmpty) {
    EXPECT_EQ(call({}), (integer_list{}));
}

TEST_F(ListReverseCallableTest, LeavesItsArgumentUnchanged) {
    const std::any arguments[] = {std::any(integer_list{integer(1), integer(2)})};
    sut(owner, remaining_steps, arguments);
    EXPECT_EQ(std::any_cast<const integer_list&>(arguments[0]), (integer_list{integer(1), integer(2)}));
}

TEST_F(ListReverseCallableTest, NeitherChargesStepsNorMakesEvaluations) {
    call({integer(1)});
    EXPECT_EQ(remaining_steps, 10u);
    EXPECT_EQ(owner.steps, 0u);
    EXPECT_TRUE(owner.evaluations.empty());
}
