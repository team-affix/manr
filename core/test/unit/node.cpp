#include <variant>
#include <gtest/gtest.h>
#include "value_objects/node.hpp"

namespace {

struct NodeTest : public ::testing::Test {
    function_definition add{
        .name = "add",
        .signature = {.parameter_types = {}, .return_type = typeid(int)},
        .implementation = function_definition::primitive(),
    };
    function_definition sub{
        .name = "sub",
        .signature = {.parameter_types = {}, .return_type = typeid(int)},
        .implementation = function_definition::primitive(),
    };
    node x{.content = node::param{.index = 0}};
    node y{.content = node::param{.index = 1}};
};

}

TEST_F(NodeTest, AParamHoldsItsIndex) {
    ASSERT_TRUE(std::holds_alternative<node::param>(y.content));
    EXPECT_EQ(std::get<node::param>(y.content).index, 1u);
}

TEST_F(NodeTest, ACallHoldsItsDefinitionAndChildrenInOrder) {
    const node sum{.content = node::call{.definition = &add, .children = {&x, &y}}};
    ASSERT_TRUE(std::holds_alternative<node::call>(sum.content));
    const node::call& call = std::get<node::call>(sum.content);
    EXPECT_EQ(call.definition, &add);
    ASSERT_EQ(call.children.size(), 2u);
    EXPECT_EQ(call.children[0], &x);
    EXPECT_EQ(call.children[1], &y);
}

TEST_F(NodeTest, ParamsWithTheSameIndexAreEqual) {
    EXPECT_EQ(x, (node{.content = node::param{.index = 0}}));
    EXPECT_NE(x, y);
}

TEST_F(NodeTest, CallsAreEqualWhenTheirDefinitionAndChildPointersAre) {
    const node first{.content = node::call{.definition = &add, .children = {&x, &y}}};
    const node same{.content = node::call{.definition = &add, .children = {&x, &y}}};
    const node other_definition{.content = node::call{.definition = &sub, .children = {&x, &y}}};
    const node swapped{.content = node::call{.definition = &add, .children = {&y, &x}}};
    EXPECT_EQ(first, same);
    EXPECT_NE(first, other_definition);
    EXPECT_NE(first, swapped);
}

TEST_F(NodeTest, ChildrenAreComparedByAddressNotByStructure) {
    const node x_copy{.content = node::param{.index = 0}};
    const node with_x{.content = node::call{.definition = &add, .children = {&x}}};
    const node with_copy{.content = node::call{.definition = &add, .children = {&x_copy}}};
    EXPECT_NE(with_x, with_copy);
}

TEST_F(NodeTest, ANullaryCallIsNotAParam) {
    const node literal{.content = node::call{.definition = &add, .children = {}}};
    EXPECT_NE(literal, x);
}
