#include <any>
#include <gtest/gtest.h>
#include "infrastructure/step_charger.hpp"
#include "value_objects/evaluation_failure.hpp"

namespace {

struct StepChargerTest : public ::testing::Test {
    size_t calls = 0;
    size_t steps_seen = 0;
    record* owner_seen = nullptr;
    step_charger sut{[this](record& owner, size_t& remaining_steps, const std::any* arguments) {
        ++calls;
        steps_seen = remaining_steps;
        owner_seen = &owner;
        return std::any(std::any_cast<int>(arguments[0]) + 1);
    }};
    record owner{.output = {}, .steps = 0, .subcalls = {}};
    std::any argument = 4;
};

}

TEST_F(StepChargerTest, ItChargesOneStepThenRunsTheCallable) {
    size_t remaining_steps = 3;
    const std::any output = sut(owner, remaining_steps, &argument);
    EXPECT_EQ(std::any_cast<int>(output), 5);
    EXPECT_EQ(remaining_steps, 2u);
    EXPECT_EQ(steps_seen, 2u);
    EXPECT_EQ(owner_seen, &owner);
}

TEST_F(StepChargerTest, TheLastStepCanBeSpent) {
    size_t remaining_steps = 1;
    sut(owner, remaining_steps, &argument);
    EXPECT_EQ(remaining_steps, 0u);
    EXPECT_EQ(calls, 1u);
}

TEST_F(StepChargerTest, WithNoStepLeftItThrowsAndDoesNotRunTheCallable) {
    size_t remaining_steps = 0;
    try {
        sut(owner, remaining_steps, &argument);
        FAIL();
    } catch (const evaluation_failure& failure) {
        EXPECT_EQ(failure.reason, evaluation_failure::reason_t::step_budget_exhausted);
    }
    EXPECT_EQ(calls, 0u);
    EXPECT_EQ(remaining_steps, 0u);
}
