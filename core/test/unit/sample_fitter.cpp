#include <memory>
#include <optional>
#include <stdexcept>
#include <vector>
#include <gtest/gtest.h>
#include "infrastructure/sample_fitter.hpp"
#include "value_objects/evaluation_failure.hpp"
#include "value_objects/expression.hpp"

namespace {

// model(x0, x1) has two roots: node 3 gives x0 and x1, node 4 gives x0 or x1. Its callable charges four steps to its
// call and makes there an evaluation holding only the roots' records.
struct SampleFitterTest : public ::testing::Test {
    sample_fitter sut;

    std::shared_ptr<expression> body =
        std::make_shared<expression>(expression{.parameter_count = 2, .roots = {3, 4}, .nodes = {}});
    static void charge(record& owner, size_t& remaining_steps) {
        remaining_steps -= 4;
        owner.steps += 4;
    }
    function_definition model{
        .name = "model",
        .parameter_count = 2,
        .callable =
            [this](record& owner, size_t& remaining_steps, const std::vector<bool>& arguments) {
                charge(owner, remaining_steps);
                std::unique_ptr<evaluation> made =
                    std::make_unique<evaluation>(evaluation{.expression = body, .arguments = arguments, .records = {}, .owners = {}});
                const bool both = arguments[0] && arguments[1];
                const bool either = arguments[0] || arguments[1];
                made->records.emplace(3, record{.output = both, .steps = 1, .evaluations = {}});
                made->records.emplace(4, record{.output = either, .steps = 1, .evaluations = {}});
                owner.evaluations.push_back(std::move(made));
                return both;
            },
        .expression = body};
    function_definition abandoned{
        .name = "abandoned",
        .parameter_count = 2,
        .callable = [](record& owner, size_t& remaining_steps, const std::vector<bool>&) -> bool {
            charge(owner, remaining_steps);
            throw evaluation_failure{.reason = evaluation_failure::reason_t::step_budget_exhausted};
        },
        .expression = body};
    function_definition broken{
        .name = "broken",
        .parameter_count = 2,
        .callable = [](record&, size_t&, const std::vector<bool>&) -> bool { throw std::logic_error("broken"); },
        .expression = body};
    sample seen{.inputs = {true, false}, .outputs = {false, true}};
    size_t remaining_steps = 20;
};

}

TEST_F(SampleFitterTest, ItReturnsTheRecordOfTheCallWhenEveryRootAgrees) {
    const std::optional<record> fitted = sut.fit_sample(model, seen, remaining_steps);
    ASSERT_TRUE(fitted.has_value());
    EXPECT_EQ(fitted.value().steps, 4u);
    ASSERT_EQ(fitted.value().evaluations.size(), 1u);
    EXPECT_EQ(fitted.value().evaluations[0]->expression, body);
}

TEST_F(SampleFitterTest, TheRecordsOutputIsTheFirstRootsBit) {
    const sample all{.inputs = {true, true}, .outputs = {true, true}};
    const std::optional<record> fitted = sut.fit_sample(model, all, remaining_steps);
    ASSERT_TRUE(fitted.has_value());
    EXPECT_TRUE(fitted.value().output);
}

TEST_F(SampleFitterTest, TheCounterKeepsWhatTheCallSpent) {
    sut.fit_sample(model, seen, remaining_steps);
    EXPECT_EQ(remaining_steps, 16u);
}

TEST_F(SampleFitterTest, ADifferentFirstOutputGivesNothingButTheCounterKeepsWhatWasSpent) {
    const sample contradicted{.inputs = {true, false}, .outputs = {true, true}};
    EXPECT_FALSE(sut.fit_sample(model, contradicted, remaining_steps).has_value());
    EXPECT_EQ(remaining_steps, 16u);
}

TEST_F(SampleFitterTest, ADifferentLaterOutputGivesNothing) {
    const sample contradicted{.inputs = {true, false}, .outputs = {false, false}};
    EXPECT_FALSE(sut.fit_sample(model, contradicted, remaining_steps).has_value());
}

TEST_F(SampleFitterTest, EachRootIsComparedWithTheOutputOfItsPlace) {
    const sample swapped{.inputs = {true, false}, .outputs = {true, false}};
    EXPECT_FALSE(sut.fit_sample(model, swapped, remaining_steps).has_value());
}

TEST_F(SampleFitterTest, AnAbandonedCallGivesNothing) {
    EXPECT_FALSE(sut.fit_sample(abandoned, seen, remaining_steps).has_value());
    EXPECT_EQ(remaining_steps, 16u);
}

TEST_F(SampleFitterTest, AnErrorThatIsNotAnEvaluationFailureComesThrough) {
    EXPECT_THROW(sut.fit_sample(broken, seen, remaining_steps), std::logic_error);
}
