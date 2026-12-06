#include <memory>
#include <string>
#include <typeindex>
#include <gtest/gtest.h>
#include "infrastructure/node_type_finder.hpp"

namespace {

struct NodeTypeFinderTest : public ::testing::Test {
    node_type_finder sut;
    type int_type{.content = std::type_index(typeid(int))};
    type string_type{.content = std::type_index(typeid(std::string))};
    type length_type{.content = function_signature{.parameter_types = {&string_type}, .return_type = &int_type}};
    std::shared_ptr<const function_definition> length = std::make_shared<const function_definition>(
        function_definition{.name = "length", .function_type = &length_type, .callable = {}});
    body syntax{{&int_type, &string_type}};
};

}

TEST_F(NodeTypeFinderTest, AParamHasTheTypeOfItsParameter) {
    syntax.insert_node(1, node{.content = node::param{.index = 1}});
    EXPECT_EQ(sut.find_type(syntax, 1), &string_type);
}

TEST_F(NodeTypeFinderTest, ACallHasTheTypeItsDefinitionReturns) {
    syntax.insert_node(1, node{.content = node::param{.index = 1}});
    syntax.insert_node(2, node{.content = node::call{.definition = length, .children = {1}}});
    EXPECT_EQ(sut.find_type(syntax, 2), &int_type);
}

TEST_F(NodeTypeFinderTest, AReferenceHasItsDefinitionsFunctionType) {
    syntax.insert_node(1, node{.content = node::reference{.definition = length}});
    EXPECT_EQ(sut.find_type(syntax, 1), &length_type);
}
