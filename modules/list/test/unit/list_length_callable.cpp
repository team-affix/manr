#include <any>
#include <cstddef>
#include <utility>
#include <gtest/gtest.h>
#include "infrastructure/list_length_callable.hpp"
#include "value_objects/integer_list.hpp"

namespace {

struct ListLengthCallableTest : public ::testing::Test {
    list_length_callable sut;
    record owner{.output = {}, .steps = 0, .evaluations = {}};
    size_t remaining_steps = 10;

    integer call(integer_list list) {
        const std::any arguments[] = {std::any(std::move(list))};
        return std::any_cast<integer>(sut(owner, remaining_steps, arguments));
    }
};

}

TEST_F(ListLengthCallableTest, TheEmptyListHasLengthZero) {
    EXPECT_EQ(call({}), integer(0));
}

TEST_F(ListLengthCallableTest, GivesHowManyIntegersTheListHoldsAsAnInteger) {
    EXPECT_EQ(call({integer(5), integer(5), integer(-1)}), integer(3));
}

TEST_F(ListLengthCallableTest, NeitherChargesStepsNorMakesEvaluations) {
    call({integer(1)});
    EXPECT_EQ(remaining_steps, 10u);
    EXPECT_EQ(owner.steps, 0u);
    EXPECT_TRUE(owner.evaluations.empty());
}
