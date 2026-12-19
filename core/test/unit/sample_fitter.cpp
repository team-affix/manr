#include <memory>
#include <optional>
#include <stdexcept>
#include <vector>
#include <gtest/gtest.h>
#include "infrastructure/bit_reader.hpp"
#include "infrastructure/sample_fitter.hpp"
#include "value_objects/evaluation_failure.hpp"
#include "value_objects/expression.hpp"

namespace {

// model(x0, x1) has two roots: node 3 gives x0 and x1, node 4 gives x0 or x1, on every row. Its callable charges four
// steps to its call and makes there an evaluation holding only the roots' records, and returns its first root's bits.
// `seen` is three rows, each different, that the model fits.
struct SampleFitterTest : public ::testing::Test {
    sample_fitter sut;
    bit_reader reader;

    std::shared_ptr<expression> body =
        std::make_shared<expression>(expression{.parameter_count = 2, .roots = {3, 4}, .nodes = {}});
    static void charge(record& owner, size_t& remaining_steps) {
        remaining_steps -= 4;
        owner.steps += 4;
    }
    std::vector<columns> handed_arguments;
    function_definition model{
        .name = "model",
        .parameter_count = 2,
        .callable =
            [this](record& owner, size_t& remaining_steps, const columns& arguments) {
                charge(owner, remaining_steps);
                handed_arguments.push_back(arguments);
                std::vector<bool> both(arguments.row_count);
                std::vector<bool> either(arguments.row_count);
                for (size_t row = 0; row < arguments.row_count; ++row) {
                    both[row] = reader.read_bit(arguments.bits[0], row) && reader.read_bit(arguments.bits[1], row);
                    either[row] = reader.read_bit(arguments.bits[0], row) || reader.read_bit(arguments.bits[1], row);
                }
                std::unique_ptr<evaluation> made = std::make_unique<evaluation>(
                    evaluation{.expression = body, .arguments = arguments, .records = {}, .owners = {}});
                made->records.emplace(3, record{.outputs = bit_column::pack(both), .steps = 1, .evaluations = {}});
                made->records.emplace(4, record{.outputs = bit_column::pack(either), .steps = 1, .evaluations = {}});
                owner.evaluations.push_back(std::move(made));
                return bit_column::pack(both);
            },
        .expression = body};
    function_definition abandoned{
        .name = "abandoned",
        .parameter_count = 2,
        .callable = [](record& owner, size_t& remaining_steps, const columns&) -> bit_column {
            charge(owner, remaining_steps);
            throw evaluation_failure{.reason = evaluation_failure::reason_t::step_budget_exhausted};
        },
        .expression = body};
    function_definition broken{
        .name = "broken",
        .parameter_count = 2,
        .callable = [](record&, size_t&, const columns&) -> bit_column { throw std::logic_error("broken"); },
        .expression = body};
    // Rows (1, 0), (1, 1), (0, 0): both gives 0, 1, 0 and either 1, 1, 0.
    sample_columns seen{.inputs = columns{.row_count = 3, .bits = {bit_column::pack({true, true, false}),
                                                                   bit_column::pack({false, true, false})}},
                        .outputs = columns{.row_count = 3, .bits = {bit_column::pack({false, true, false}),
                                                                    bit_column::pack({true, true, false})}}};
    size_t remaining_steps = 20;
};

}

TEST_F(SampleFitterTest, ItReturnsTheRecordOfTheCallWhenEveryRootAgreesOnEveryRow) {
    const std::optional<record> fitted = sut.fit_samples(model, seen, remaining_steps);
    ASSERT_TRUE(fitted.has_value());
    EXPECT_EQ(fitted.value().steps, 4u);
    ASSERT_EQ(fitted.value().evaluations.size(), 1u);
    EXPECT_EQ(fitted.value().evaluations[0]->expression, body);
}

TEST_F(SampleFitterTest, TheModelIsCalledOnceOnTheInputColumnsOfEverySample) {
    sut.fit_samples(model, seen, remaining_steps);
    EXPECT_EQ(handed_arguments, (std::vector<columns>{seen.inputs}));
}

TEST_F(SampleFitterTest, TheRecordsOutputsAreTheFirstRootsBitsOnEveryRow) {
    const std::optional<record> fitted = sut.fit_samples(model, seen, remaining_steps);
    ASSERT_TRUE(fitted.has_value());
    EXPECT_EQ(fitted.value().outputs, bit_column::pack({false, true, false}));
}

TEST_F(SampleFitterTest, OneSampleFitsOnItsOwn) {
    const sample_columns one{.inputs = columns{.row_count = 1, .bits = {bit_column::pack({true}),
                                                                        bit_column::pack({true})}},
                             .outputs = columns{.row_count = 1, .bits = {bit_column::pack({true}),
                                                                         bit_column::pack({true})}}};
    const std::optional<record> fitted = sut.fit_samples(model, one, remaining_steps);
    ASSERT_TRUE(fitted.has_value());
    EXPECT_EQ(fitted.value().outputs, bit_column::pack({true}));
}

TEST_F(SampleFitterTest, TheCounterKeepsWhatTheCallSpent) {
    sut.fit_samples(model, seen, remaining_steps);
    EXPECT_EQ(remaining_steps, 16u);
}

TEST_F(SampleFitterTest, ADifferentFirstOutputGivesNothingButTheCounterKeepsWhatWasSpent) {
    seen.outputs.bits[0] = bit_column::pack({true, true, false});
    EXPECT_FALSE(sut.fit_samples(model, seen, remaining_steps).has_value());
    EXPECT_EQ(remaining_steps, 16u);
}

TEST_F(SampleFitterTest, ADifferentLaterOutputGivesNothing) {
    seen.outputs.bits[1] = bit_column::pack({false, true, false});
    EXPECT_FALSE(sut.fit_samples(model, seen, remaining_steps).has_value());
}

TEST_F(SampleFitterTest, ADifferentBitOnTheLastRowAloneGivesNothing) {
    seen.outputs.bits[1] = bit_column::pack({true, true, true});
    EXPECT_FALSE(sut.fit_samples(model, seen, remaining_steps).has_value());
}

TEST_F(SampleFitterTest, EachRootIsComparedWithTheOutputOfItsPlace) {
    std::swap(seen.outputs.bits[0], seen.outputs.bits[1]);
    EXPECT_FALSE(sut.fit_samples(model, seen, remaining_steps).has_value());
}

TEST_F(SampleFitterTest, EachRowIsComparedWithItsOwnOutputs) {
    // The rows' outputs, reversed: right bits in every column, but on the wrong rows.
    seen.outputs.bits = {bit_column::pack({false, true, false}), bit_column::pack({false, true, true})};
    EXPECT_FALSE(sut.fit_samples(model, seen, remaining_steps).has_value());
}

TEST_F(SampleFitterTest, AnAbandonedCallGivesNothing) {
    EXPECT_FALSE(sut.fit_samples(abandoned, seen, remaining_steps).has_value());
    EXPECT_EQ(remaining_steps, 16u);
}

TEST_F(SampleFitterTest, AnErrorThatIsNotAnEvaluationFailureComesThrough) {
    EXPECT_THROW(sut.fit_samples(broken, seen, remaining_steps), std::logic_error);
}
