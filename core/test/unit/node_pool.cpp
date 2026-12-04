#include <gtest/gtest.h>
#include "infrastructure/node_pool.hpp"

namespace {

struct NodePoolTest : public ::testing::Test {
    node_pool pool;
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
};

}

TEST_F(NodePoolTest, EqualParamsShareOneAddress) {
    const node* first = pool.intern(node{.content = node::param{.index = 0}});
    const node* second = pool.intern(node{.content = node::param{.index = 0}});
    EXPECT_EQ(first, second);
    EXPECT_EQ(pool.size(), 1u);
}

TEST_F(NodePoolTest, TheInternedNodeEqualsTheGivenOne) {
    const node given{.content = node::param{.index = 3}};
    EXPECT_EQ(*pool.intern(given), given);
}

TEST_F(NodePoolTest, StructurallyEqualTreesShareOneAddress) {
    const node* x = pool.intern(node{.content = node::param{.index = 0}});
    const node* first = pool.intern(node{.content = node::call{.definition = &add, .children = {x, x}}});
    const node* x_again = pool.intern(node{.content = node::param{.index = 0}});
    const node* second = pool.intern(node{.content = node::call{.definition = &add, .children = {x_again, x_again}}});
    EXPECT_EQ(first, second);
    EXPECT_EQ(pool.size(), 2u);
}

TEST_F(NodePoolTest, DifferentIndicesGiveDifferentAddresses) {
    EXPECT_NE(pool.intern(node{.content = node::param{.index = 0}}),
              pool.intern(node{.content = node::param{.index = 1}}));
}

TEST_F(NodePoolTest, DifferentDefinitionsGiveDifferentAddresses) {
    const node* x = pool.intern(node{.content = node::param{.index = 0}});
    EXPECT_NE(pool.intern(node{.content = node::call{.definition = &add, .children = {x}}}),
              pool.intern(node{.content = node::call{.definition = &sub, .children = {x}}}));
}

TEST_F(NodePoolTest, DifferentChildOrderGivesDifferentAddresses) {
    const node* x = pool.intern(node{.content = node::param{.index = 0}});
    const node* y = pool.intern(node{.content = node::param{.index = 1}});
    EXPECT_NE(pool.intern(node{.content = node::call{.definition = &add, .children = {x, y}}}),
              pool.intern(node{.content = node::call{.definition = &add, .children = {y, x}}}));
}

TEST_F(NodePoolTest, AParamAndANullaryCallDiffer) {
    EXPECT_NE(pool.intern(node{.content = node::param{.index = 0}}),
              pool.intern(node{.content = node::call{.definition = &add, .children = {}}}));
}

TEST_F(NodePoolTest, AddressesStayValidAsThePoolGrows) {
    const node* x = pool.intern(node{.content = node::param{.index = 0}});
    for (size_t index = 1; index < 1000; ++index)
        pool.intern(node{.content = node::param{.index = index}});
    EXPECT_EQ(pool.intern(node{.content = node::param{.index = 0}}), x);
    EXPECT_EQ(std::get<node::param>(x->content).index, 0u);
}
