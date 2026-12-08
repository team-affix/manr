#include <any>
#include <cstddef>
#include <gtest/gtest.h>
#include "infrastructure/boolean_and_callable.hpp"

namespace {

struct BooleanAndCallableTest : public ::testing::Test {
    boolean_and_callable sut;
    record owner{.output = {}, .steps = 0, .evaluations = {}};
    size_t remaining_steps = 10;

    bool call(bool left, bool right) {
        const std::any arguments[] = {std::any(left), std::any(right)};
        return std::any_cast<bool>(sut(owner, remaining_steps, arguments));
    }
};

}


TEST_F(BooleanAndCallableTest, IsTrueOnlyWhenBothArgumentsAreTrue) {
    EXPECT_TRUE(call(true, true));
    EXPECT_FALSE(call(true, false));
    EXPECT_FALSE(call(false, true));
    EXPECT_FALSE(call(false, false));
}

TEST_F(BooleanAndCallableTest, NeitherChargesStepsNorMakesEvaluations) {
    call(true, false);
    EXPECT_EQ(remaining_steps, 10u);
    EXPECT_EQ(owner.steps, 0u);
    EXPECT_TRUE(owner.evaluations.empty());
}
