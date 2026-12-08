#include <memory>
#include <stdexcept>
#include <string>
#include <typeindex>
#include <gtest/gtest.h>
#include "infrastructure/type_finder.hpp"

namespace {

// e(int, string): 0 = length(2), 1 = a reference to length, 2 = param 1, 3 = param 0, 4 = param 2 (out of range).
struct TypeFinderTest : public ::testing::Test {
    type_finder sut;

    type int_type{.content = std::type_index(typeid(int))};
    type string_type{.content = std::type_index(typeid(std::string))};
    type length_type{.content = function_signature{.parameter_types = {&string_type}, .return_type = &int_type}};
    std::shared_ptr<const function_definition> length = std::make_shared<const function_definition>(
        function_definition{.name = "length", .function_type = &length_type, .callable = {}, .expression = nullptr});
    expression e{.parameter_types = {&int_type, &string_type},
                 .root = 0,
                 .nodes = {{0, node{.content = node::call{.definition = length, .children = {2}}}},
                           {1, node{.content = node::reference{.definition = length}}},
                           {2, node{.content = node::param{.index = 1}}},
                           {3, node{.content = node::param{.index = 0}}},
                           {4, node{.content = node::param{.index = 2}}}}};
};

}

TEST_F(TypeFinderTest, ACallsTypeIsWhatItsDefinitionReturns) {
    EXPECT_EQ(sut.find_type(e, 0), &int_type);
}

TEST_F(TypeFinderTest, AReferencesTypeIsItsDefinitionsFunctionType) {
    EXPECT_EQ(sut.find_type(e, 1), &length_type);
}

TEST_F(TypeFinderTest, AParamsTypeIsItsParametersType) {
    EXPECT_EQ(sut.find_type(e, 2), &string_type);
    EXPECT_EQ(sut.find_type(e, 3), &int_type);
}

TEST_F(TypeFinderTest, AParamPastTheParametersIsRefused) {
    EXPECT_THROW(sut.find_type(e, 4), std::out_of_range);
}

TEST_F(TypeFinderTest, ANodeNotInTheExpressionIsRefused) {
    EXPECT_THROW(sut.find_type(e, 9), std::out_of_range);
}
