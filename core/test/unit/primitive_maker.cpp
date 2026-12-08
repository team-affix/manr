#include <any>
#include <memory>
#include <typeindex>
#include <gtest/gtest.h>
#include "infrastructure/primitive_maker.hpp"
#include "value_objects/evaluation.hpp"
#include "value_objects/evaluation_failure.hpp"

namespace {

// The domain's callable subtracts its second argument from its first and notes what it was handed.
struct PrimitiveMakerTest : public ::testing::Test {
    primitive_maker sut;

    type int_type{.content = std::type_index(typeid(int))};
    type subtract_type{
        .content = function_signature{.parameter_types = {&int_type, &int_type}, .return_type = &int_type}};
    size_t calls = 0;
    size_t steps_seen = 0;
    record* owner_seen = nullptr;
    function_definition::callable_t subtract = [this](record& owner, size_t& remaining_steps,
                                                      const std::any* arguments) {
        ++calls;
        steps_seen = remaining_steps;
        owner_seen = &owner;
        return std::any(std::any_cast<int>(arguments[0]) - std::any_cast<int>(arguments[1]));
    };
    record owner{.output = {}, .steps = 0, .evaluations = {}};
    std::any arguments[2] = {std::any(10), std::any(3)};
};

}

TEST_F(PrimitiveMakerTest, ThePrimitiveHasTheGivenNameAndType) {
    const std::shared_ptr<const function_definition> made = sut.make_primitive("subtract", &subtract_type, subtract);
    EXPECT_EQ(made->name, "subtract");
    EXPECT_EQ(made->function_type, &subtract_type);
}

TEST_F(PrimitiveMakerTest, ThePrimitiveHasNoExpression) {
    EXPECT_EQ(sut.make_primitive("subtract", &subtract_type, subtract)->expression, nullptr);
}

TEST_F(PrimitiveMakerTest, CallingThePrimitiveRunsTheDomainsCallableOnTheArguments) {
    const std::shared_ptr<const function_definition> made = sut.make_primitive("subtract", &subtract_type, subtract);
    size_t remaining_steps = 5;
    EXPECT_EQ(std::any_cast<int>(made->callable(owner, remaining_steps, arguments)), 7);
    EXPECT_EQ(calls, 1u);
    EXPECT_EQ(owner_seen, &owner);
}

TEST_F(PrimitiveMakerTest, CallingThePrimitiveChargesOneStepFirst) {
    const std::shared_ptr<const function_definition> made = sut.make_primitive("subtract", &subtract_type, subtract);
    size_t remaining_steps = 5;
    made->callable(owner, remaining_steps, arguments);
    EXPECT_EQ(steps_seen, 4u);
    EXPECT_EQ(remaining_steps, 4u);
    EXPECT_EQ(owner.steps, 1u);
}

TEST_F(PrimitiveMakerTest, WithNoStepLeftThePrimitiveThrowsAndDoesNotRunTheDomainsCallable) {
    const std::shared_ptr<const function_definition> made = sut.make_primitive("subtract", &subtract_type, subtract);
    size_t remaining_steps = 0;
    EXPECT_THROW(made->callable(owner, remaining_steps, arguments), evaluation_failure);
    EXPECT_EQ(calls, 0u);
    EXPECT_EQ(owner.steps, 0u);
}

TEST_F(PrimitiveMakerTest, EachPrimitiveIsANewDefinition) {
    EXPECT_NE(sut.make_primitive("subtract", &subtract_type, subtract),
              sut.make_primitive("subtract", &subtract_type, subtract));
}
