#include <memory>
#include <optional>
#include <stdexcept>
#include <vector>
#include <gtest/gtest.h>
#include "infrastructure/example_fitter.hpp"

namespace {

// Each definition charges four steps to its call and makes one (empty) evaluation there.
struct ExampleFitterTest : public ::testing::Test {
    example_fitter sut;

    static void charge(record& owner, size_t& remaining_steps) {
        remaining_steps -= 4;
        owner.steps += 4;
        owner.evaluations.push_back(
            std::make_unique<evaluation>(evaluation{.expression = nullptr, .arguments = {}, .records = {}, .owners = {}}));
    }
    function_definition conjunction{
        .name = "and",
        .parameter_count = 2,
        .callable =
            [](record& owner, size_t& remaining_steps, const std::vector<bool>& arguments) {
                charge(owner, remaining_steps);
                return arguments[0] && arguments[1];
            },
        .expression = nullptr};
    function_definition abandoned{
        .name = "abandoned",
        .parameter_count = 2,
        .callable = [](record& owner, size_t& remaining_steps, const std::vector<bool>&) -> bool {
            charge(owner, remaining_steps);
            throw evaluation_failure{.reason = evaluation_failure::reason_t::step_budget_exhausted};
        },
        .expression = nullptr};
    function_definition broken{
        .name = "broken",
        .parameter_count = 2,
        .callable = [](record&, size_t&, const std::vector<bool>&) -> bool { throw std::logic_error("broken"); },
        .expression = nullptr};
    example seen{.inputs = {true, true}, .output = true};
    size_t remaining_steps = 20;
};

}

TEST_F(ExampleFitterTest, ItReturnsTheRecordOfTheCallWhenTheOutputAgrees) {
    const std::optional<record> fitted = sut.fit_example(conjunction, seen, remaining_steps);
    ASSERT_TRUE(fitted.has_value());
    EXPECT_TRUE(fitted.value().output);
    EXPECT_EQ(fitted.value().steps, 4u);
    EXPECT_EQ(fitted.value().evaluations.size(), 1u);
}

TEST_F(ExampleFitterTest, AFalseOutputAgreesWithAFalseExample) {
    const example falsified{.inputs = {true, false}, .output = false};
    const std::optional<record> fitted = sut.fit_example(conjunction, falsified, remaining_steps);
    ASSERT_TRUE(fitted.has_value());
    EXPECT_FALSE(fitted.value().output);
}

TEST_F(ExampleFitterTest, TheCounterKeepsWhatTheCallSpent) {
    sut.fit_example(conjunction, seen, remaining_steps);
    EXPECT_EQ(remaining_steps, 16u);
}

TEST_F(ExampleFitterTest, ADifferentOutputGivesNothingButTheCounterKeepsWhatWasSpent) {
    const example contradicted{.inputs = {true, false}, .output = true};
    EXPECT_FALSE(sut.fit_example(conjunction, contradicted, remaining_steps).has_value());
    EXPECT_EQ(remaining_steps, 16u);
}

TEST_F(ExampleFitterTest, AnAbandonedCallGivesNothing) {
    EXPECT_FALSE(sut.fit_example(abandoned, seen, remaining_steps).has_value());
    EXPECT_EQ(remaining_steps, 16u);
}

TEST_F(ExampleFitterTest, AnErrorThatIsNotAnEvaluationFailureComesThrough) {
    EXPECT_THROW(sut.fit_example(broken, seen, remaining_steps), std::logic_error);
}
