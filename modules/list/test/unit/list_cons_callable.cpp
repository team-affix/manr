#include <any>
#include <cstddef>
#include <utility>
#include <gtest/gtest.h>
#include "infrastructure/list_cons_callable.hpp"
#include "value_objects/integer_list.hpp"

namespace {

struct ListConsCallableTest : public ::testing::Test {
    list_cons_callable sut;
    record owner{.output = {}, .steps = 0, .evaluations = {}};
    size_t remaining_steps = 10;

    integer_list call(integer head, integer_list rest) {
        const std::any arguments[] = {std::any(std::move(head)), std::any(std::move(rest))};
        return std::any_cast<integer_list>(sut(owner, remaining_steps, arguments));
    }
};

}

TEST_F(ListConsCallableTest, PutsTheIntegerInFrontOfTheList) {
    EXPECT_EQ(call(integer(0), {integer(1), integer(2)}), (integer_list{integer(0), integer(1), integer(2)}));
}

TEST_F(ListConsCallableTest, ConsOntoTheEmptyListGivesASingleton) {
    EXPECT_EQ(call(integer(7), {}), (integer_list{integer(7)}));
}

TEST_F(ListConsCallableTest, LeavesTheListArgumentUnchanged) {
    const std::any arguments[] = {std::any(integer(0)), std::any(integer_list{integer(1)})};
    sut(owner, remaining_steps, arguments);
    EXPECT_EQ(std::any_cast<const integer_list&>(arguments[1]), integer_list{integer(1)});
}

TEST_F(ListConsCallableTest, NeitherChargesStepsNorMakesEvaluations) {
    call(integer(1), {});
    EXPECT_EQ(remaining_steps, 10u);
    EXPECT_EQ(owner.steps, 0u);
    EXPECT_TRUE(owner.evaluations.empty());
}
