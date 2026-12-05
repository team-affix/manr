#include <any>
#include <typeindex>
#include <variant>
#include <gtest/gtest.h>
#include "value_objects/function_definition.hpp"

namespace {

struct FunctionDefinitionTest : public ::testing::Test {
    function_definition add{
        .name = "add",
        .signature = {.parameter_types = {typeid(int), typeid(int)}, .return_type = typeid(int)},
        .implementation = function_definition::primitive([](const std::any* args) {
            return std::any(std::any_cast<int>(args[0]) + std::any_cast<int>(args[1]));
        }),
    };
    function_definition square{
        .name = "square",
        .signature = {.parameter_types = {typeid(int)}, .return_type = typeid(int)},
        .implementation = context_id{7},
    };
    const std::any args[2] = {2, 3};
};

}

TEST_F(FunctionDefinitionTest, APrimitiveComputesTheResultFromTheArgumentValues) {
    const auto& call = std::get<function_definition::primitive>(add.implementation);
    EXPECT_EQ(std::any_cast<int>(call(args)), 5);
}

TEST_F(FunctionDefinitionTest, APrimitivesResultHoldsTheReturnType) {
    const auto& call = std::get<function_definition::primitive>(add.implementation);
    EXPECT_EQ(std::type_index(call(args).type()), add.signature.return_type);
}

TEST_F(FunctionDefinitionTest, ABodyHoldsItsIdAndNoCallable) {
    ASSERT_TRUE(std::holds_alternative<context_id>(square.implementation));
    EXPECT_EQ(std::get<context_id>(square.implementation), 7u);
}

TEST_F(FunctionDefinitionTest, TheSignatureNamesTheParameterAndReturnTypes) {
    const function_signature expected{
        .parameter_types = {typeid(int), typeid(int)},
        .return_type = typeid(int),
    };
    EXPECT_EQ(add.signature, expected);
}
