#include <any>
#include <memory>
#include <vector>
#include <gtest/gtest.h>
#include "infrastructure/function_applier.hpp"

namespace {

// The definition joins its three int arguments into one number, digit by digit, and notes what it was handed.
struct FunctionApplierTest : public ::testing::Test {
    function_applier sut;

    size_t steps_seen = 0;
    record* owner_seen = nullptr;
    std::shared_ptr<const function_definition> join = std::make_shared<const function_definition>(function_definition{
        .name = "join",
        .function_type = nullptr,
        .callable =
            [this](record& owner, size_t& remaining_steps, const std::any* arguments) {
                steps_seen = remaining_steps;
                owner_seen = &owner;
                remaining_steps -= 2;
                owner.steps += 2;
                return std::any(std::any_cast<int>(arguments[0]) * 100 + std::any_cast<int>(arguments[1]) * 10 +
                                std::any_cast<int>(arguments[2]));
            },
        .expression = nullptr});
    record owner{.output = {}, .steps = 0, .evaluations = {}};
    size_t remaining_steps = 9;
};

}

TEST_F(FunctionApplierTest, TheCapturedArgumentsComeBeforeTheGivenOnes) {
    const function_value applied{.definition = join, .captured = {std::any(1), std::any(2)}};
    EXPECT_EQ(std::any_cast<int>(sut.apply_function(applied, owner, remaining_steps, {std::any(3)})), 123);
}

TEST_F(FunctionApplierTest, AFunctionWithNothingCapturedIsAppliedToTheGivenArgumentsAlone) {
    const function_value applied{.definition = join, .captured = {}};
    EXPECT_EQ(std::any_cast<int>(
                  sut.apply_function(applied, owner, remaining_steps, {std::any(4), std::any(5), std::any(6)})),
              456);
}

TEST_F(FunctionApplierTest, AFunctionWithEveryArgumentCapturedIsAppliedToNothingMore) {
    const function_value applied{.definition = join, .captured = {std::any(7), std::any(8), std::any(9)}};
    EXPECT_EQ(std::any_cast<int>(sut.apply_function(applied, owner, remaining_steps, {})), 789);
}

TEST_F(FunctionApplierTest, TheDefinitionIsHandedTheGivenRecordAndCounter) {
    const function_value applied{.definition = join, .captured = {std::any(1), std::any(2)}};
    sut.apply_function(applied, owner, remaining_steps, {std::any(3)});
    EXPECT_EQ(owner_seen, &owner);
    EXPECT_EQ(steps_seen, 9u);
    EXPECT_EQ(remaining_steps, 7u);
    EXPECT_EQ(owner.steps, 2u);
}

TEST_F(FunctionApplierTest, TheFunctionValueIsLeftUnchanged) {
    const function_value applied{.definition = join, .captured = {std::any(1), std::any(2)}};
    sut.apply_function(applied, owner, remaining_steps, {std::any(3)});
    EXPECT_EQ(applied.captured.size(), 2u);
}
