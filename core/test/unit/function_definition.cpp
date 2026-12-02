#include <any>
#include <functional>
#include <gtest/gtest.h>
#include "value_objects/function_definition.hpp"

namespace {

struct FunctionDefinitionTest : public ::testing::Test {
    value_type int_type{
        .equals = [](const std::any& left, const std::any& right) {
            return std::any_cast<int>(left) == std::any_cast<int>(right);
        },
        .hash = [](const std::any& value) { return std::hash<int>{}(std::any_cast<int>(value)); },
    };
    function_definition add{
        .name = "add",
        .signature = {.parameter_types = {&int_type, &int_type}, .return_type = &int_type},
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

TEST_F(FunctionDefinitionTest, TheResultComparesEqualThroughTheReturnType) {
    const value_type& return_type = *add.signature.return_type;
    const std::any five = 5;
    EXPECT_TRUE(return_type.equals(add.call(args), five));
    EXPECT_EQ(return_type.hash(add.call(args)), return_type.hash(five));
}

TEST_F(FunctionDefinitionTest, TheSignatureNamesTheParameterAndReturnTypes) {
    const function_signature expected{.parameter_types = {&int_type, &int_type}, .return_type = &int_type};
    EXPECT_EQ(add.signature, expected);
}
