#include <any>
#include <typeindex>
#include <gtest/gtest.h>
#include "value_objects/function_definition.hpp"

namespace {

struct FunctionDefinitionTest : public ::testing::Test {
    function_definition add{
        .name = "add",
        .signature = {.parameter_types = {typeid(int), typeid(int)}, .return_type = typeid(int)},
        .call = [](const std::any* args) {
            return std::any(std::any_cast<int>(args[0]) + std::any_cast<int>(args[1]));
        },
    };
    const std::any args[2] = {2, 3};
};

}

TEST_F(FunctionDefinitionTest, CallComputesTheResultFromTheArgumentValues) {
    EXPECT_EQ(std::any_cast<int>(add.call(args)), 5);
}

TEST_F(FunctionDefinitionTest, TheResultHoldsTheReturnType) {
    EXPECT_EQ(std::type_index(add.call(args).type()), add.signature.return_type);
}

TEST_F(FunctionDefinitionTest, TheSignatureNamesTheParameterAndReturnTypes) {
    const function_signature expected{
        .parameter_types = {typeid(int), typeid(int)},
        .return_type = typeid(int),
    };
    EXPECT_EQ(add.signature, expected);
}
