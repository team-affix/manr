#include <any>
#include <cstddef>
#include <gtest/gtest.h>
#include "infrastructure/boolean_xor_callable.hpp"

namespace {

struct BooleanXorCallableTest : public ::testing::Test {
    boolean_xor_callable sut;
    record owner{.output = {}, .steps = 0, .evaluations = {}};
    size_t remaining_steps = 10;

    bool call(bool left, bool right) {
        const std::any arguments[] = {std::any(left), std::any(right)};
        return std::any_cast<bool>(sut(owner, remaining_steps, arguments));
    }
};

}


TEST_F(BooleanXorCallableTest, IsTrueOnlyWhenTheArgumentsDiffer) {
    EXPECT_FALSE(call(true, true));
    EXPECT_TRUE(call(true, false));
    EXPECT_TRUE(call(false, true));
    EXPECT_FALSE(call(false, false));
}

TEST_F(BooleanXorCallableTest, NeitherChargesStepsNorMakesEvaluations) {
    call(true, false);
    EXPECT_EQ(remaining_steps, 10u);
    EXPECT_EQ(owner.steps, 0u);
    EXPECT_TRUE(owner.evaluations.empty());
}
