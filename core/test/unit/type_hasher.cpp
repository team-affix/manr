#include <string>
#include <typeindex>
#include <gtest/gtest.h>
#include "infrastructure/type_hasher.hpp"

namespace {

struct TypeHasherTest : public ::testing::Test {
    type_hasher sut;

    type int_type{.content = std::type_index(typeid(int))};
    type string_type{.content = std::type_index(typeid(std::string))};
    type int_to_string{.content = function_signature{.parameter_types = {&int_type}, .return_type = &string_type}};
};

}

TEST_F(TypeHasherTest, ABaseTypeHashesAsItsCppType) {
    EXPECT_EQ(sut(int_type), std::type_index(typeid(int)).hash_code());
}

TEST_F(TypeHasherTest, TwoEqualBaseTypesHashAlike) {
    const type other{.content = std::type_index(typeid(int))};
    EXPECT_EQ(sut(other), sut(int_type));
}

TEST_F(TypeHasherTest, TwoEqualFunctionTypesHashAlike) {
    const type other{.content = function_signature{.parameter_types = {&int_type}, .return_type = &string_type}};
    EXPECT_EQ(sut(other), sut(int_to_string));
}

TEST_F(TypeHasherTest, AFunctionTypeWithNoParametersHashesAsItsReturnTypesAddress) {
    const type nullary{.content = function_signature{.parameter_types = {}, .return_type = &int_type}};
    EXPECT_EQ(sut(nullary), std::hash<const type*>{}(&int_type));
}

TEST_F(TypeHasherTest, FunctionTypesDifferingInTheReturnTypeHashApart) {
    const type int_to_int{.content = function_signature{.parameter_types = {&int_type}, .return_type = &int_type}};
    EXPECT_NE(sut(int_to_int), sut(int_to_string));
}

TEST_F(TypeHasherTest, FunctionTypesDifferingInParameterOrderHashApart) {
    const type forward{
        .content = function_signature{.parameter_types = {&int_type, &string_type}, .return_type = &int_type}};
    const type backward{
        .content = function_signature{.parameter_types = {&string_type, &int_type}, .return_type = &int_type}};
    EXPECT_NE(sut(forward), sut(backward));
}

TEST_F(TypeHasherTest, AFunctionTypeHashesItsPartsByAddress) {
    const type int_copy{.content = std::type_index(typeid(int))};
    const type to_copy{.content = function_signature{.parameter_types = {&int_copy}, .return_type = &string_type}};
    EXPECT_NE(sut(to_copy), sut(int_to_string));
}
