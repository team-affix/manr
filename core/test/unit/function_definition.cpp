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
        .hash = [](const std::any& payload) { return std::hash<int>{}(std::any_cast<int>(payload)); },
    };
    function_definition add{
        .name = "add",
        .signature = {.parameter_types = {&int_type, &int_type}, .return_type = &int_type},
        .call = [this](const value* args) {
            return value{
                .payload = std::any_cast<int>(args[0].payload) + std::any_cast<int>(args[1].payload),
                .type = &int_type,
            };
        },
    };
};

}

TEST_F(FunctionDefinitionTest, CallComputesTheResultFromTheArgumentValues) {
    const value args[] = {{.payload = 2, .type = &int_type}, {.payload = 3, .type = &int_type}};
    const value result = add.call(args);
    EXPECT_EQ(std::any_cast<int>(result.payload), 5);
    EXPECT_EQ(result.type, &int_type);
}

TEST_F(FunctionDefinitionTest, TheResultComparesEqualThroughItsType) {
    const value args[] = {{.payload = 2, .type = &int_type}, {.payload = 3, .type = &int_type}};
    const value five{.payload = 5, .type = &int_type};
    EXPECT_TRUE(int_type.equals(add.call(args).payload, five.payload));
    EXPECT_EQ(int_type.hash(add.call(args).payload), int_type.hash(five.payload));
}

TEST_F(FunctionDefinitionTest, TheSignatureNamesTheParameterAndReturnTypes) {
    const function_signature expected{.parameter_types = {&int_type, &int_type}, .return_type = &int_type};
    EXPECT_EQ(add.signature, expected);
}
