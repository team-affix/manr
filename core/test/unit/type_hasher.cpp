#include <string>
#include <typeindex>
#include <gtest/gtest.h>
#include "infrastructure/type_hasher.hpp"

namespace {

struct TypeHasherTest : public ::testing::Test {
    type_hasher sut;
    type int_type{.content = std::type_index(typeid(int))};
    type string_type{.content = std::type_index(typeid(std::string))};
};

}

TEST_F(TypeHasherTest, EqualBaseTypesHashEqual) {
    EXPECT_EQ(sut(int_type), sut(type{.content = std::type_index(typeid(int))}));
}

TEST_F(TypeHasherTest, EqualFunctionTypesHashEqual) {
    const type first{.content = function_signature{.parameter_types = {&int_type}, .return_type = &string_type}};
    const type second{.content = function_signature{.parameter_types = {&int_type}, .return_type = &string_type}};
    EXPECT_EQ(sut(first), sut(second));
}

TEST_F(TypeHasherTest, TheOrderOfParametersChangesTheHash) {
    const type first{
        .content = function_signature{.parameter_types = {&int_type, &string_type}, .return_type = &int_type}};
    const type second{
        .content = function_signature{.parameter_types = {&string_type, &int_type}, .return_type = &int_type}};
    EXPECT_NE(sut(first), sut(second));
}
