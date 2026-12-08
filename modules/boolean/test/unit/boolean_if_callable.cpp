#include <any>
#include <cstddef>
#include <string>
#include <utility>
#include <gtest/gtest.h>
#include "infrastructure/boolean_if_callable.hpp"
#include "value_objects/integer.hpp"

namespace {

struct BooleanIfCallableTest : public ::testing::Test {
    boolean_if_callable sut;
    record owner{.output = {}, .steps = 0, .evaluations = {}};
    size_t remaining_steps = 10;

    std::any call(bool condition, std::any then_value, std::any else_value) {
        const std::any arguments[] = {std::any(condition), std::move(then_value), std::move(else_value)};
        return sut(owner, remaining_steps, arguments);
    }
};

}

TEST_F(BooleanIfCallableTest, GivesTheSecondArgumentWhenTheConditionIsTrue) {
    EXPECT_EQ(std::any_cast<integer>(call(true, std::any(integer(1)), std::any(integer(2)))), integer(1));
}

TEST_F(BooleanIfCallableTest, GivesTheThirdArgumentWhenTheConditionIsFalse) {
    EXPECT_EQ(std::any_cast<integer>(call(false, std::any(integer(1)), std::any(integer(2)))), integer(2));
}

TEST_F(BooleanIfCallableTest, PassesAnArmOfAnyPayloadThroughUnchanged) {
    EXPECT_EQ(std::any_cast<std::string>(call(true, std::any(std::string("yes")), std::any(std::string("no")))),
              "yes");
}

TEST_F(BooleanIfCallableTest, NeitherChargesStepsNorMakesEvaluations) {
    call(true, std::any(integer(1)), std::any(integer(2)));
    EXPECT_EQ(remaining_steps, 10u);
    EXPECT_EQ(owner.steps, 0u);
    EXPECT_TRUE(owner.evaluations.empty());
}
