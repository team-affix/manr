#include <any>
#include <memory>
#include <optional>
#include <stdexcept>
#include <typeindex>
#include <gmock/gmock.h>
#include <gtest/gtest.h>
#include "infrastructure/example_fitter.hpp"

namespace {

using ::testing::_;
using ::testing::NiceMock;
using ::testing::Return;

struct MockCompareValues {
    MOCK_METHOD(bool, compare_values, (const type*, const std::any&, const std::any&), (const));
};

// Each definition charges four steps to its call and makes one (empty) evaluation there.
struct ExampleFitterTest : public ::testing::Test {
    NiceMock<MockCompareValues> compare_values;
    example_fitter<NiceMock<MockCompareValues>> sut{compare_values};

    type int_type{.content = std::type_index(typeid(int))};
    type bool_type{.content = std::type_index(typeid(bool))};
    type subtract_type{
        .content = function_signature{.parameter_types = {&int_type, &int_type}, .return_type = &bool_type}};
    static void charge(record& owner, size_t& remaining_steps) {
        remaining_steps -= 4;
        owner.steps += 4;
        owner.evaluations.push_back(
            std::make_unique<evaluation>(evaluation{.expression = nullptr, .arguments = {}, .records = {}}));
    }
    function_definition subtract{
        .name = "subtract",
        .function_type = &subtract_type,
        .callable =
            [](record& owner, size_t& remaining_steps, const std::any* arguments) {
                charge(owner, remaining_steps);
                return std::any(std::any_cast<int>(arguments[0]) - std::any_cast<int>(arguments[1]));
            },
        .expression = nullptr};
    function_definition abandoned{
        .name = "abandoned",
        .function_type = &subtract_type,
        .callable = [](record& owner, size_t& remaining_steps, const std::any*) -> std::any {
            charge(owner, remaining_steps);
            throw evaluation_failure{.reason = evaluation_failure::reason_t::step_budget_exhausted};
        },
        .expression = nullptr};
    function_definition broken{
        .name = "broken",
        .function_type = &subtract_type,
        .callable = [](record&, size_t&, const std::any*) -> std::any { throw std::logic_error("broken"); },
        .expression = nullptr};
    example seen{.inputs = {std::any(10), std::any(3)}, .output = std::any(7)};
    size_t remaining_steps = 20;
};

}

TEST_F(ExampleFitterTest, ItReturnsTheRecordOfTheCallWhenTheOutputAgrees) {
    ON_CALL(compare_values, compare_values(_, _, _)).WillByDefault(Return(true));
    const std::optional<record> fitted = sut.fit_example(subtract, seen, remaining_steps);
    ASSERT_TRUE(fitted.has_value());
    EXPECT_EQ(std::any_cast<int>(fitted.value().output), 7);
    EXPECT_EQ(fitted.value().steps, 4u);
    EXPECT_EQ(fitted.value().evaluations.size(), 1u);
}

TEST_F(ExampleFitterTest, TheCounterKeepsWhatTheCallSpent) {
    ON_CALL(compare_values, compare_values(_, _, _)).WillByDefault(Return(true));
    sut.fit_example(subtract, seen, remaining_steps);
    EXPECT_EQ(remaining_steps, 16u);
}

TEST_F(ExampleFitterTest, TheOutputIsComparedWithTheExamplesAtTheReturnType) {
    EXPECT_CALL(compare_values, compare_values(&bool_type, _, _))
        .WillOnce([](const type*, const std::any& left, const std::any& right) {
            EXPECT_EQ(std::any_cast<int>(left), 7);
            EXPECT_EQ(std::any_cast<int>(right), 7);
            return true;
        });
    sut.fit_example(subtract, seen, remaining_steps);
}

TEST_F(ExampleFitterTest, ADifferentOutputGivesNothingButTheCounterKeepsWhatWasSpent) {
    ON_CALL(compare_values, compare_values(_, _, _)).WillByDefault(Return(false));
    EXPECT_FALSE(sut.fit_example(subtract, seen, remaining_steps).has_value());
    EXPECT_EQ(remaining_steps, 16u);
}

TEST_F(ExampleFitterTest, AnAbandonedCallGivesNothingWithoutComparing) {
    EXPECT_CALL(compare_values, compare_values(_, _, _)).Times(0);
    EXPECT_FALSE(sut.fit_example(abandoned, seen, remaining_steps).has_value());
    EXPECT_EQ(remaining_steps, 16u);
}

TEST_F(ExampleFitterTest, AnErrorThatIsNotAnEvaluationFailureComesThrough) {
    EXPECT_CALL(compare_values, compare_values(_, _, _)).Times(0);
    EXPECT_THROW(sut.fit_example(broken, seen, remaining_steps), std::logic_error);
}
