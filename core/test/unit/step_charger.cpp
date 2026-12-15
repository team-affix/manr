#include <vector>
#include <gtest/gtest.h>
#include "infrastructure/step_charger.hpp"
#include "value_objects/evaluation_failure.hpp"

namespace {

// The wrapped callable negates its argument and notes what it was handed.
struct StepChargerTest : public ::testing::Test {
    size_t calls = 0;
    size_t steps_seen = 0;
    size_t owner_steps_seen = 0;
    record* owner_seen = nullptr;
    step_charger sut{[this](record& owner, size_t& remaining_steps, const std::vector<bool>& arguments) {
        ++calls;
        steps_seen = remaining_steps;
        owner_steps_seen = owner.steps;
        owner_seen = &owner;
        return !arguments[0];
    }};
    record owner{.output = false, .steps = 0, .evaluations = {}};
    std::vector<bool> arguments{false};
};

}

TEST_F(StepChargerTest, ItReturnsWhatTheWrappedCallableReturns) {
    size_t remaining_steps = 3;
    EXPECT_TRUE(sut(owner, remaining_steps, arguments));
    EXPECT_FALSE(sut(owner, remaining_steps, std::vector<bool>{true}));
}

TEST_F(StepChargerTest, ItTakesOneStepFromTheCounterBeforeRunningTheCallable) {
    size_t remaining_steps = 3;
    sut(owner, remaining_steps, arguments);
    EXPECT_EQ(remaining_steps, 2u);
    EXPECT_EQ(steps_seen, 2u);
}

TEST_F(StepChargerTest, ItChargesOneStepToTheRecordBeforeRunningTheCallable) {
    size_t remaining_steps = 3;
    sut(owner, remaining_steps, arguments);
    EXPECT_EQ(owner.steps, k_call_steps);
    EXPECT_EQ(owner_steps_seen, 1u);
}

TEST_F(StepChargerTest, ItAddsToTheStepsTheRecordAlreadyHas) {
    owner.steps = 6;
    size_t remaining_steps = 3;
    sut(owner, remaining_steps, arguments);
    EXPECT_EQ(owner.steps, 7u);
}

TEST_F(StepChargerTest, ItHandsTheCallableTheSameRecord) {
    size_t remaining_steps = 3;
    sut(owner, remaining_steps, arguments);
    EXPECT_EQ(owner_seen, &owner);
}

TEST_F(StepChargerTest, TheLastStepCanBeSpent) {
    size_t remaining_steps = 1;
    sut(owner, remaining_steps, arguments);
    EXPECT_EQ(remaining_steps, 0u);
    EXPECT_EQ(calls, 1u);
}

TEST_F(StepChargerTest, EachCallIsChargedAgain) {
    size_t remaining_steps = 5;
    sut(owner, remaining_steps, arguments);
    sut(owner, remaining_steps, arguments);
    EXPECT_EQ(remaining_steps, 3u);
    EXPECT_EQ(owner.steps, 2u);
    EXPECT_EQ(calls, 2u);
}

TEST_F(StepChargerTest, WithNoStepLeftItThrowsABudgetFailure) {
    size_t remaining_steps = 0;
    try {
        sut(owner, remaining_steps, arguments);
        FAIL();
    } catch (const evaluation_failure& failure) {
        EXPECT_EQ(failure.reason, evaluation_failure::reason_t::step_budget_exhausted);
    }
}

TEST_F(StepChargerTest, WithNoStepLeftItChargesNothingAndDoesNotRunTheCallable) {
    size_t remaining_steps = 0;
    EXPECT_THROW(sut(owner, remaining_steps, arguments), evaluation_failure);
    EXPECT_EQ(calls, 0u);
    EXPECT_EQ(remaining_steps, 0u);
    EXPECT_EQ(owner.steps, 0u);
}

TEST_F(StepChargerTest, AFailureOfTheCallableComesThroughAfterTheStepIsCharged) {
    const step_charger failing{[](record&, size_t&, const std::vector<bool>&) -> bool {
        throw evaluation_failure{.reason = evaluation_failure::reason_t::size_limit_exceeded};
    }};
    size_t remaining_steps = 3;
    EXPECT_THROW(failing(owner, remaining_steps, arguments), evaluation_failure);
    EXPECT_EQ(remaining_steps, 2u);
    EXPECT_EQ(owner.steps, 1u);
}
