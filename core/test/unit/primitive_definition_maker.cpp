#include <any>
#include <typeindex>
#include <gtest/gtest.h>
#include "infrastructure/primitive_definition_maker.hpp"
#include "value_objects/evaluation_failure.hpp"
#include "value_objects/record.hpp"

namespace {

struct PrimitiveDefinitionMakerTest : public ::testing::Test {
    primitive_definition_maker sut;
    type int_type{.content = std::type_index(typeid(int))};
    type negate_type{.content = function_signature{.parameter_types = {&int_type}, .return_type = &int_type}};
    std::shared_ptr<const function_definition> negate = sut.make_primitive_definition(
        "negate", &negate_type,
        [](record&, size_t&, const std::any* arguments) { return std::any(-std::any_cast<int>(arguments[0])); });
    record owner{.output = {}, .steps = 0, .subcalls = {}};
    std::any argument = 4;
};

}

TEST_F(PrimitiveDefinitionMakerTest, TheDefinitionHoldsItsNameAndType) {
    EXPECT_EQ(negate->name, "negate");
    EXPECT_EQ(negate->function_type, &negate_type);
}

TEST_F(PrimitiveDefinitionMakerTest, CallingItRunsTheCallableAndChargesOneStep) {
    size_t remaining_steps = 5;
    EXPECT_EQ(std::any_cast<int>(negate->callable(owner, remaining_steps, &argument)), -4);
    EXPECT_EQ(remaining_steps, 4u);
}

TEST_F(PrimitiveDefinitionMakerTest, CallingItWithNoStepLeftThrows) {
    size_t remaining_steps = 0;
    EXPECT_THROW(negate->callable(owner, remaining_steps, &argument), evaluation_failure);
}
