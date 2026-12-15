#include <cstddef>
#include <vector>
#include <gtest/gtest.h>
#include "infrastructure/boolean_constant_callable.hpp"

namespace {

struct BooleanConstantCallableTest : public ::testing::Test {
    record owner{.output = false, .steps = 0, .evaluations = {}};
    size_t remaining_steps = 10;
};

}

TEST_F(BooleanConstantCallableTest, TrueGivesTrue) {
    const boolean_constant_callable sut(true);
    EXPECT_TRUE(sut(owner, remaining_steps, std::vector<bool>{}));
}

TEST_F(BooleanConstantCallableTest, FalseGivesFalse) {
    const boolean_constant_callable sut(false);
    EXPECT_FALSE(sut(owner, remaining_steps, std::vector<bool>{}));
}

TEST_F(BooleanConstantCallableTest, NeitherChargesStepsNorMakesEvaluations) {
    const boolean_constant_callable sut(true);
    sut(owner, remaining_steps, std::vector<bool>{});
    EXPECT_EQ(remaining_steps, 10u);
    EXPECT_EQ(owner.steps, 0u);
    EXPECT_TRUE(owner.evaluations.empty());
}
