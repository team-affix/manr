#include <memory>
#include <vector>
#include <gtest/gtest.h>
#include "infrastructure/bit_reader.hpp"
#include "infrastructure/primitive_maker.hpp"
#include "value_objects/bit_column.hpp"
#include "value_objects/evaluation.hpp"
#include "value_objects/evaluation_failure.hpp"

namespace {

// The domain's callable gives its first argument and not its second on every row, and notes what it was handed.
// `arguments` is four rows covering every pair of bits.
struct PrimitiveMakerTest : public ::testing::Test {
    primitive_maker sut;

    size_t calls = 0;
    size_t steps_seen = 0;
    record* owner_seen = nullptr;
    std::vector<columns> arguments_seen;
    function_definition::callable_t and_not = [this](record& owner, size_t& remaining_steps,
                                                     const columns& arguments) {
        ++calls;
        steps_seen = remaining_steps;
        owner_seen = &owner;
        arguments_seen.push_back(arguments);
        const bit_reader reader;
        std::vector<bool> given(arguments.row_count);
        for (size_t row = 0; row < arguments.row_count; ++row)
            given[row] = reader.read_bit(arguments.bits[0], row) && !reader.read_bit(arguments.bits[1], row);
        return bit_column::pack(given);
    };
    record owner{.outputs = {}, .steps = 0, .evaluations = {}};
    columns arguments{.row_count = 4,
                      .bits = {bit_column::pack({false, false, true, true}),
                               bit_column::pack({false, true, false, true})}};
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
    EXPECT_EQ(made->callable(owner, remaining_steps, arguments), bit_column::pack({false, false, true, false}));
    const columns one{.row_count = 1, .bits = {bit_column::pack({true}), bit_column::pack({true})}};
    EXPECT_EQ(made->callable(owner, remaining_steps, one), bit_column::pack({false}));
    EXPECT_EQ(calls, 2u);
    EXPECT_EQ(owner_seen, &owner);
    ASSERT_EQ(arguments_seen.size(), 2u);
    EXPECT_EQ(arguments_seen[0], arguments);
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
