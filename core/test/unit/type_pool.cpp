#include <string>
#include <typeindex>
#include <gtest/gtest.h>
#include "infrastructure/type_pool.hpp"

namespace {

struct TypePoolTest : public ::testing::Test {
    type_pool sut;
    const type* int_type = sut.intern(type{.content = std::type_index(typeid(int))});
    const type* string_type = sut.intern(type{.content = std::type_index(typeid(std::string))});
};

}

TEST_F(TypePoolTest, EqualBaseTypesGetOneAddress) {
    EXPECT_EQ(sut.intern(type{.content = std::type_index(typeid(int))}), int_type);
}

TEST_F(TypePoolTest, DifferentBaseTypesGetDifferentAddresses) {
    EXPECT_NE(int_type, string_type);
}

TEST_F(TypePoolTest, AnInternedTypeHoldsItsContent) {
    EXPECT_EQ(std::get<std::type_index>(int_type->content), std::type_index(typeid(int)));
}

TEST_F(TypePoolTest, EqualFunctionTypesGetOneAddress) {
    const type* first = sut.intern(
        type{.content = function_signature{.parameter_types = {int_type, string_type}, .return_type = int_type}});
    const type* second = sut.intern(
        type{.content = function_signature{.parameter_types = {int_type, string_type}, .return_type = int_type}});
    EXPECT_EQ(first, second);
}

TEST_F(TypePoolTest, FunctionTypesDifferingInOneParameterAreDifferent) {
    const type* first = sut.intern(
        type{.content = function_signature{.parameter_types = {int_type, string_type}, .return_type = int_type}});
    const type* second = sut.intern(
        type{.content = function_signature{.parameter_types = {string_type, int_type}, .return_type = int_type}});
    EXPECT_NE(first, second);
}

TEST_F(TypePoolTest, AFunctionTypeCanTakeAFunctionType) {
    const type* inner =
        sut.intern(type{.content = function_signature{.parameter_types = {int_type}, .return_type = int_type}});
    const type* outer =
        sut.intern(type{.content = function_signature{.parameter_types = {inner}, .return_type = int_type}});
    EXPECT_NE(inner, outer);
    EXPECT_EQ(std::get<function_signature>(outer->content).parameter_types.at(0), inner);
}

TEST_F(TypePoolTest, AddressesStayValidAsThePoolGrows) {
    const type* previous = int_type;
    for (size_t arity = 0; arity < 200; ++arity)
        previous = sut.intern(
            type{.content = function_signature{.parameter_types = {previous}, .return_type = int_type}});
    EXPECT_EQ(std::get<std::type_index>(int_type->content), std::type_index(typeid(int)));
    EXPECT_EQ(sut.intern(type{.content = std::type_index(typeid(int))}), int_type);
}
