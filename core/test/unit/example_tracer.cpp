#include <any>
#include <memory>
#include <optional>
#include <typeindex>
#include <gmock/gmock.h>
#include <gtest/gtest.h>
#include "infrastructure/example_tracer.hpp"
#include "infrastructure/invocation_registry.hpp"

namespace {

using ::testing::_;
using ::testing::NiceMock;
using ::testing::Return;

struct MockCompareValues {
    MOCK_METHOD(bool, compare_values, (const type*, const std::any&, const std::any&), (const));
};

// The registry only builds the invocation the traced callable makes.
struct ExampleTracerTest : public ::testing::Test {
    invocation_registry registry;
    NiceMock<MockCompareValues> compare_values;
    example_tracer<NiceMock<MockCompareValues>> sut{compare_values};

    type int_type{.content = std::type_index(typeid(int))};
    type subtract_type{
        .content = function_signature{.parameter_types = {&int_type, &int_type}, .return_type = &int_type}};
    std::shared_ptr<const body> syntax = std::make_shared<const body>(std::vector<const type*>{});
    function_definition subtract{
        .name = "subtract",
        .function_type = &subtract_type,
        .callable = [this](record& owner, size_t& remaining_steps, const std::any* arguments) {
            remaining_steps -= 4;
            owner.subcalls.push_back(registry.make_invocation(syntax, {}));
            return std::any(std::any_cast<int>(arguments[0]) - std::any_cast<int>(arguments[1]));
        }};
    function_definition fail{
        .name = "fail",
        .function_type = &subtract_type,
        .callable = [this](record& owner, size_t& remaining_steps, const std::any*) -> std::any {
            remaining_steps = 0;
            owner.subcalls.push_back(registry.make_invocation(syntax, {}));
            throw evaluation_failure{.reason = evaluation_failure::reason_t::step_budget_exhausted};
        }};
    example seen{.inputs = {std::any(10), std::any(3)}, .output = std::any(7)};
    size_t remaining_steps = 20;
};

}

TEST_F(ExampleTracerTest, ItReturnsTheRecordOfTheCallWhenTheOutputAgrees) {
    ON_CALL(compare_values, compare_values(_, _, _)).WillByDefault(Return(true));
    const std::optional<record> traced = sut.try_trace(subtract, seen, remaining_steps);
    ASSERT_TRUE(traced.has_value());
    EXPECT_EQ(std::any_cast<int>(traced.value().output), 7);
    EXPECT_EQ(traced.value().steps, 4u);
    EXPECT_EQ(traced.value().subcalls.size(), 1u);
    EXPECT_EQ(remaining_steps, 16u);
}

TEST_F(ExampleTracerTest, TheOutputIsComparedWithTheExamplesAtTheReturnType) {
    EXPECT_CALL(compare_values, compare_values(&int_type, _, _))
        .WillOnce([](const type*, const std::any& left, const std::any& right) {
            EXPECT_EQ(std::any_cast<int>(left), 7);
            EXPECT_EQ(std::any_cast<int>(right), 7);
            return true;
        });
    sut.try_trace(subtract, seen, remaining_steps);
}

TEST_F(ExampleTracerTest, ADifferentOutputGivesNothingAndLeavesNoInvocation) {
    ON_CALL(compare_values, compare_values(_, _, _)).WillByDefault(Return(false));
    EXPECT_FALSE(sut.try_trace(subtract, seen, remaining_steps).has_value());
    EXPECT_TRUE(registry.get_scratch_invocations(syntax.get()).empty());
}

TEST_F(ExampleTracerTest, AnAbandonedCallGivesNothingAndLeavesNoInvocation) {
    EXPECT_CALL(compare_values, compare_values(_, _, _)).Times(0);
    EXPECT_FALSE(sut.try_trace(fail, seen, remaining_steps).has_value());
    EXPECT_TRUE(registry.get_scratch_invocations(syntax.get()).empty());
    EXPECT_EQ(remaining_steps, 0u);
}
