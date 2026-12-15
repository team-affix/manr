#include <memory>
#include <vector>
#include <gtest/gtest.h>
#include "infrastructure/primitive_maker.hpp"
#include "value_objects/evaluation.hpp"
#include "value_objects/evaluation_failure.hpp"

namespace {

// The domain's callable gives its first argument and not its second, and notes what it was handed.
struct PrimitiveMakerTest : public ::testing::Test {
    primitive_maker sut;

    size_t calls = 0;
    size_t steps_seen = 0;
    record* owner_seen = nullptr;
    function_definition::callable_t and_not = [this](record& owner, size_t& remaining_steps,
                                                     const std::vector<bool>& arguments) {
        ++calls;
        steps_seen = remaining_steps;
        owner_seen = &owner;
        return arguments[0] && !arguments[1];
    };
    record owner{.output = false, .steps = 0, .evaluations = {}};
    std::vector<bool> arguments{true, false};
};

}

TEST_F(PrimitiveMakerTest, ThePrimitiveHasTheGivenNameAndParameterCount) {
    const std::shared_ptr<const function_definition> made = sut.make_primitive("and_not", 2, and_not);
    EXPECT_EQ(made->name, "and_not");
    EXPECT_EQ(made->parameter_count, 2u);
}

TEST_F(PrimitiveMakerTest, ThePrimitiveHasNoExpression) {
    EXPECT_EQ(sut.make_primitive("and_not", 2, and_not)->expression, nullptr);
}

TEST_F(PrimitiveMakerTest, CallingThePrimitiveRunsTheDomainsCallableOnTheArguments) {
    const std::shared_ptr<const function_definition> made = sut.make_primitive("and_not", 2, and_not);
    size_t remaining_steps = 5;
    EXPECT_TRUE(made->callable(owner, remaining_steps, arguments));
    EXPECT_FALSE(made->callable(owner, remaining_steps, std::vector<bool>{true, true}));
    EXPECT_EQ(calls, 2u);
    EXPECT_EQ(owner_seen, &owner);
}

TEST_F(PrimitiveMakerTest, CallingThePrimitiveChargesOneStepFirst) {
    const std::shared_ptr<const function_definition> made = sut.make_primitive("and_not", 2, and_not);
    size_t remaining_steps = 5;
    made->callable(owner, remaining_steps, arguments);
    EXPECT_EQ(steps_seen, 4u);
    EXPECT_EQ(remaining_steps, 4u);
    EXPECT_EQ(owner.steps, 1u);
}

TEST_F(PrimitiveMakerTest, WithNoStepLeftThePrimitiveThrowsAndDoesNotRunTheDomainsCallable) {
    const std::shared_ptr<const function_definition> made = sut.make_primitive("and_not", 2, and_not);
    size_t remaining_steps = 0;
    EXPECT_THROW(made->callable(owner, remaining_steps, arguments), evaluation_failure);
    EXPECT_EQ(calls, 0u);
    EXPECT_EQ(owner.steps, 0u);
}

TEST_F(PrimitiveMakerTest, EachPrimitiveIsANewDefinition) {
    EXPECT_NE(sut.make_primitive("and_not", 2, and_not), sut.make_primitive("and_not", 2, and_not));
}
