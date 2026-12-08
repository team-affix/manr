#include <string>
#include <typeindex>
#include <vector>
#include <gtest/gtest.h>
#include "infrastructure/type_pool.hpp"

namespace {

struct TypePoolTest : public ::testing::Test {
    type_pool sut;

    const type* int_type = sut.intern(type{.content = std::type_index(typeid(int))});
    const type* string_type = sut.intern(type{.content = std::type_index(typeid(std::string))});
};

}

TEST_F(TypePoolTest, InterningGivesATypeEqualToTheOneInterned) {
    EXPECT_EQ(*int_type, (type{.content = std::type_index(typeid(int))}));
}

TEST_F(TypePoolTest, EqualBaseTypesGetOneAddress) {
    EXPECT_EQ(sut.intern(type{.content = std::type_index(typeid(int))}), int_type);
}

TEST_F(TypePoolTest, DifferentBaseTypesGetDifferentAddresses) {
    EXPECT_NE(int_type, string_type);
}

TEST_F(TypePoolTest, EqualFunctionTypesGetOneAddress) {
    const type* first = sut.intern(
        type{.content = function_signature{.parameter_types = {int_type}, .return_type = string_type}});
    const type* second = sut.intern(
        type{.content = function_signature{.parameter_types = {int_type}, .return_type = string_type}});
    EXPECT_EQ(first, second);
}

TEST_F(TypePoolTest, DifferentFunctionTypesGetDifferentAddresses) {
    const type* first = sut.intern(
        type{.content = function_signature{.parameter_types = {int_type}, .return_type = string_type}});
    const type* second = sut.intern(
        type{.content = function_signature{.parameter_types = {string_type}, .return_type = string_type}});
    EXPECT_NE(first, second);
}

TEST_F(TypePoolTest, AddressesStayValidAsThePoolGrows) {
    std::vector<const type*> made;
    std::vector<const type*> parameter_types;
    for (int arity = 0; arity < 200; ++arity) {
        made.push_back(
            sut.intern(type{.content = function_signature{.parameter_types = parameter_types, .return_type = int_type}}));
        parameter_types.push_back(int_type);
    }
    EXPECT_EQ(*int_type, (type{.content = std::type_index(typeid(int))}));
    parameter_types.clear();
    for (const type* interned : made) {
        EXPECT_EQ(
            sut.intern(type{.content = function_signature{.parameter_types = parameter_types, .return_type = int_type}}),
            interned);
        parameter_types.push_back(int_type);
    }
}

TEST_F(TypePoolTest, TwoPoolsInternApart) {
    type_pool other;
    EXPECT_NE(other.intern(type{.content = std::type_index(typeid(int))}), int_type);
}
