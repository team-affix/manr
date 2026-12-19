#include <memory>
#include <optional>
#include <stdexcept>
#include <vector>
#include <gtest/gtest.h>
#include "infrastructure/column_fitter.hpp"
#include "value_objects/bit_column.hpp"
#include "value_objects/evaluation_failure.hpp"

namespace {

// Each definition charges four steps to its call and makes one (empty) evaluation there. `seen` is four rows, each
// pair of bits once, with the and of each.
struct ColumnFitterTest : public ::testing::Test {
    column_fitter sut;

    static void charge(record& owner, size_t& remaining_steps) {
        remaining_steps -= 4;
        owner.steps += 4;
        owner.evaluations.push_back(std::make_unique<evaluation>(
            evaluation{.expression = nullptr, .arguments = {}, .records = {}, .owners = {}}));
    }
    std::vector<columns> handed_arguments;
    function_definition conjunction{
        .name = "and",
        .parameter_count = 2,
        .callable =
            [this](record& owner, size_t& remaining_steps, const columns& arguments) {
                charge(owner, remaining_steps);
                handed_arguments.push_back(arguments);
                bit_column given = arguments.bits[0];
                for (size_t word = 0; word < given.words.size(); ++word)
                    given.words[word] &= arguments.bits[1].words[word];
                return given;
            },
        .expression = nullptr};
    function_definition abandoned{
        .name = "abandoned",
        .parameter_count = 2,
        .callable = [](record& owner, size_t& remaining_steps, const columns&) -> bit_column {
            charge(owner, remaining_steps);
            throw evaluation_failure{.reason = evaluation_failure::reason_t::step_budget_exhausted};
        },
        .expression = nullptr};
    function_definition broken{
        .name = "broken",
        .parameter_count = 2,
        .callable = [](record&, size_t&, const columns&) -> bit_column { throw std::logic_error("broken"); },
        .expression = nullptr};
    example_columns seen{
        .inputs = columns{.row_count = 4,
                          .bits = {bit_column::pack({false, false, true, true}),
                                   bit_column::pack({false, true, false, true})}},
        .output = bit_column::pack({false, false, false, true})};
    size_t remaining_steps = 20;
};

}

TEST_F(ColumnFitterTest, ItReturnsTheRecordOfTheCallWhenTheOutputAgreesOnEveryRow) {
    const std::optional<record> fitted = sut.fit_columns(conjunction, seen, remaining_steps);
    ASSERT_TRUE(fitted.has_value());
    EXPECT_EQ(fitted.value().outputs, bit_column::pack({false, false, false, true}));
    EXPECT_EQ(fitted.value().steps, 4u);
    EXPECT_EQ(fitted.value().evaluations.size(), 1u);
}

TEST_F(ColumnFitterTest, TheDefinitionIsCalledOnceOnTheInputColumns) {
    sut.fit_columns(conjunction, seen, remaining_steps);
    EXPECT_EQ(handed_arguments, (std::vector<columns>{seen.inputs}));
}

TEST_F(ColumnFitterTest, OneTrueRowAgreesWithATrueOutput) {
    const example_columns one{
        .inputs = columns{.row_count = 1, .bits = {bit_column::pack({true}), bit_column::pack({true})}},
        .output = bit_column::pack({true})};
    const std::optional<record> fitted = sut.fit_columns(conjunction, one, remaining_steps);
    ASSERT_TRUE(fitted.has_value());
    EXPECT_EQ(fitted.value().outputs, bit_column::pack({true}));
}

TEST_F(ColumnFitterTest, OneFalseRowAgreesWithAFalseOutput) {
    const example_columns one{
        .inputs = columns{.row_count = 1, .bits = {bit_column::pack({true}), bit_column::pack({false})}},
        .output = bit_column::pack({false})};
    const std::optional<record> fitted = sut.fit_columns(conjunction, one, remaining_steps);
    ASSERT_TRUE(fitted.has_value());
    EXPECT_EQ(fitted.value().outputs, bit_column::pack({false}));
}

TEST_F(ColumnFitterTest, TheCounterKeepsWhatTheCallSpent) {
    sut.fit_columns(conjunction, seen, remaining_steps);
    EXPECT_EQ(remaining_steps, 16u);
}

TEST_F(ColumnFitterTest, ADifferentOutputOnOneRowGivesNothingButTheCounterKeepsWhatWasSpent) {
    seen.output = bit_column::pack({false, false, true, true});
    EXPECT_FALSE(sut.fit_columns(conjunction, seen, remaining_steps).has_value());
    EXPECT_EQ(remaining_steps, 16u);
}

TEST_F(ColumnFitterTest, ADifferentOutputOnTheLastRowAloneGivesNothing) {
    seen.output = bit_column::pack({false, false, false, false});
    EXPECT_FALSE(sut.fit_columns(conjunction, seen, remaining_steps).has_value());
}

TEST_F(ColumnFitterTest, EachRowIsComparedWithItsOwnOutput) {
    seen.output = bit_column::pack({true, false, false, false});
    EXPECT_FALSE(sut.fit_columns(conjunction, seen, remaining_steps).has_value());
}

TEST_F(ColumnFitterTest, NoRowsAgreeWithNoOutputs) {
    const example_columns none{.inputs = columns{.row_count = 0, .bits = {bit_column::pack({}), bit_column::pack({})}},
                               .output = bit_column::pack({})};
    const std::optional<record> fitted = sut.fit_columns(conjunction, none, remaining_steps);
    ASSERT_TRUE(fitted.has_value());
    EXPECT_EQ(fitted.value().outputs.row_count, 0u);
}

TEST_F(ColumnFitterTest, AnAbandonedCallGivesNothing) {
    EXPECT_FALSE(sut.fit_columns(abandoned, seen, remaining_steps).has_value());
    EXPECT_EQ(remaining_steps, 16u);
}

TEST_F(ColumnFitterTest, AnErrorThatIsNotAnEvaluationFailureComesThrough) {
    EXPECT_THROW(sut.fit_columns(broken, seen, remaining_steps), std::logic_error);
}
