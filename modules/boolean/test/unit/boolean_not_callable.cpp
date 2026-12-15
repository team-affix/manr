#include <cstddef>
#include <vector>
#include <gtest/gtest.h>
#include "infrastructure/boolean_not_callable.hpp"

namespace {

struct BooleanNotCallableTest : public ::testing::Test {
    boolean_not_callable sut;
    record owner{.output = false, .steps = 0, .evaluations = {}};
    size_t remaining_steps = 10;

    bool call(bool value) {
        return sut(owner, remaining_steps, std::vector<bool>{value});
    }
};

}

TEST_F(BooleanNotCallableTest, TurnsTrueIntoFalse) {
    EXPECT_FALSE(call(true));
}

TEST_F(BooleanNotCallableTest, TurnsFalseIntoTrue) {
    EXPECT_TRUE(call(false));
}

TEST_F(BooleanNotCallableTest, NeitherChargesStepsNorMakesEvaluations) {
    call(true);
    EXPECT_EQ(remaining_steps, 10u);
    EXPECT_EQ(owner.steps, 0u);
    EXPECT_TRUE(owner.evaluations.empty());
}
