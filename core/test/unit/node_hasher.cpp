#include <gtest/gtest.h>
#include "infrastructure/node_hasher.hpp"

namespace {

struct NodeHasherTest : public ::testing::Test {
    node_hasher hasher;
    function_definition add{
        .name = "add",
        .signature = {.parameter_types = {}, .return_type = typeid(int)},
        .implementation = function_definition::primitive(),
    };
    node x{.content = node::param{.index = 0}};
    node y{.content = node::param{.index = 1}};
};

}

TEST_F(NodeHasherTest, EqualParamsHashEqually) {
    EXPECT_EQ(hasher(x), hasher(node{.content = node::param{.index = 0}}));
}

TEST_F(NodeHasherTest, EqualCallsHashEqually) {
    const node first{.content = node::call{.definition = &add, .children = {&x, &y}}};
    const node same{.content = node::call{.definition = &add, .children = {&x, &y}}};
    EXPECT_EQ(hasher(first), hasher(same));
}

TEST_F(NodeHasherTest, ParamIndicesAreDistinguished) {
    EXPECT_NE(hasher(x), hasher(y));
}

TEST_F(NodeHasherTest, ChildOrderIsDistinguished) {
    const node first{.content = node::call{.definition = &add, .children = {&x, &y}}};
    const node swapped{.content = node::call{.definition = &add, .children = {&y, &x}}};
    EXPECT_NE(hasher(first), hasher(swapped));
}

TEST_F(NodeHasherTest, AParamAndANullaryCallAreDistinguished) {
    const node literal{.content = node::call{.definition = &add, .children = {}}};
    EXPECT_NE(hasher(x), hasher(literal));
}
