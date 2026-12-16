#include <vector>
#include <gtest/gtest.h>
#include "infrastructure/step_charger.hpp"
#include "value_objects/evaluation_failure.hpp"

namespace {

// The wrapped callable negates its first argument on every row and notes what it was handed. `arguments` is three
// rows that differ.
struct StepChargerTest : public ::testing::Test {
    size_t calls = 0;
    size_t steps_seen = 0;
    size_t owner_steps_seen = 0;
    record* owner_seen = nullptr;
    std::vector<columns> arguments_seen;
    step_charger sut{[this](record& owner, size_t& remaining_steps, const columns& arguments) {
        ++calls;
        steps_seen = remaining_steps;
        owner_steps_seen = owner.steps;
        owner_seen = &owner;
        arguments_seen.push_back(arguments);
        std::vector<bool> negated(arguments.row_count);
        for (size_t row = 0; row < arguments.row_count; ++row)
            negated[row] = !arguments.bits[0][row];
        return negated;
    }};
    record owner{.outputs = {}, .steps = 0, .evaluations = {}};
    columns arguments{.row_count = 3, .bits = {{false, true, false}}};
};

}

TEST_F(StepChargerTest, ItReturnsWhatTheWrappedCallableReturnsOnEveryRow) {
    size_t remaining_steps = 3;
    EXPECT_EQ(sut(owner, remaining_steps, arguments), (std::vector<bool>{true, false, true}));
    EXPECT_EQ(sut(owner, remaining_steps, columns{.row_count = 2, .bits = {{true, false}}}),
              (std::vector<bool>{false, true}));
}

TEST_F(StepChargerTest, ItHandsTheCallableTheArgumentsUnchanged) {
    size_t remaining_steps = 3;
    sut(owner, remaining_steps, arguments);
    EXPECT_EQ(arguments_seen, (std::vector<columns>{arguments}));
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

TEST_F(StepChargerTest, ItChargesOneStepPerRowAndNotOnePerRowCounted) {
    const columns many{.row_count = 8, .bits = {{true, false, true, true, false, false, true, false}}};
    size_t remaining_steps = 3;
    sut(owner, remaining_steps, many);
    EXPECT_EQ(remaining_steps, 2u);
    EXPECT_EQ(owner.steps, 1u);
}

TEST_F(StepChargerTest, ACallOnNoRowsIsStillCharged) {
    size_t remaining_steps = 3;
    EXPECT_TRUE(sut(owner, remaining_steps, columns{.row_count = 0, .bits = {{}}}).empty());
    EXPECT_EQ(remaining_steps, 2u);
    EXPECT_EQ(owner.steps, 1u);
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
    const step_charger failing{[](record&, size_t&, const columns&) -> std::vector<bool> {
        throw evaluation_failure{.reason = evaluation_failure::reason_t::size_limit_exceeded};
    }};
    size_t remaining_steps = 3;
    EXPECT_THROW(failing(owner, remaining_steps, arguments), evaluation_failure);
    EXPECT_EQ(remaining_steps, 2u);
    EXPECT_EQ(owner.steps, 1u);
}
