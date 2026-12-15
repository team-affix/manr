#include <cstddef>
#include <vector>
#include <gtest/gtest.h>
#include "infrastructure/boolean_and_callable.hpp"

namespace {

struct BooleanAndCallableTest : public ::testing::Test {
    boolean_and_callable sut;
    record owner{.output = false, .steps = 0, .evaluations = {}};
    size_t remaining_steps = 10;

    bool call(bool left, bool right) {
        return sut(owner, remaining_steps, std::vector<bool>{left, right});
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
