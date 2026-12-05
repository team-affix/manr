#include <any>
#include <gtest/gtest.h>
#include "value_objects/function_value.hpp"

namespace {

struct FunctionValueTest : public ::testing::Test {
    function_definition add{
        .name = "add",
        .signature = {.parameter_types = {typeid(int), typeid(int)}, .return_type = typeid(int)},
        .implementation = function_definition::primitive(),
    };
};

}

TEST_F(FunctionValueTest, ItKeepsItsDefinitionAndCapturedArguments) {
    const function_value add_three{.definition = &add, .captured = {std::any(3)}};
    EXPECT_EQ(add_three.definition, &add);
    ASSERT_EQ(add_three.captured.size(), 1u);
    EXPECT_EQ(std::any_cast<int>(add_three.captured[0]), 3);
}

TEST_F(FunctionValueTest, ItTravelsInsideAnAnyLikeAnyOtherValue) {
    const std::any carried = function_value{.definition = &add, .captured = {}};
    const function_value& unpacked = std::any_cast<const function_value&>(carried);
    EXPECT_EQ(unpacked.definition, &add);
    EXPECT_TRUE(unpacked.captured.empty());
}
