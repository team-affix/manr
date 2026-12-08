#include <memory>
#include <stdexcept>
#include <typeindex>
#include <variant>
#include <gtest/gtest.h>
#include "infrastructure/node_replacer.hpp"
#include "value_objects/type.hpp"

namespace {

// e: 0 = add(1, 2), 1 = param 0, 2 = negate(3), 3 = param 1; 4 = param 0 and 5 = a reference, both unplaced.
struct NodeReplacerTest : public ::testing::Test {
    node_replacer sut;

    type int_type{.content = std::type_index(typeid(int))};
    std::shared_ptr<const function_definition> add = std::make_shared<const function_definition>(
        function_definition{.name = "add", .function_type = nullptr, .callable = {}, .expression = nullptr});
    std::shared_ptr<const function_definition> negate = std::make_shared<const function_definition>(
        function_definition{.name = "negate", .function_type = nullptr, .callable = {}, .expression = nullptr});
    expression e{.parameter_types = {&int_type, &int_type},
                 .root = 0,
                 .nodes = {{0, node{.content = node::call{.definition = add, .children = {1, 2}}}},
                           {1, node{.content = node::param{.index = 0}}},
                           {2, node{.content = node::call{.definition = negate, .children = {3}}}},
                           {3, node{.content = node::param{.index = 1}}},
                           {4, node{.content = node::param{.index = 0}}},
                           {5, node{.content = node::reference{.definition = negate}}}}};

    const std::vector<node_id>& children_of(node_id id) const {
        return std::get<node::call>(e.nodes.at(id).content).children;
    }
};

}

TEST_F(NodeReplacerTest, ReplacingTheRootMakesTheReplacementTheRoot) {
    sut.replace_node(e, 0, 4);
    EXPECT_EQ(e.root, 4u);
}

TEST_F(NodeReplacerTest, ReplacingTheRootLeavesEveryNodeInPlace) {
    const expression before = e;
    sut.replace_node(e, 0, 4);
    EXPECT_EQ(e.nodes, before.nodes);
}

TEST_F(NodeReplacerTest, AFirstChildIsReplacedInItsParentsSlot) {
    sut.replace_node(e, 1, 4);
    EXPECT_EQ(children_of(0), (std::vector<node_id>{4, 2}));
}

TEST_F(NodeReplacerTest, ALaterChildIsReplacedInItsParentsSlot) {
    sut.replace_node(e, 2, 5);
    EXPECT_EQ(children_of(0), (std::vector<node_id>{1, 5}));
}

TEST_F(NodeReplacerTest, ADeeperChildIsReplacedInItsOwnParent) {
    sut.replace_node(e, 3, 4);
    EXPECT_EQ(children_of(2), (std::vector<node_id>{4}));
    EXPECT_EQ(children_of(0), (std::vector<node_id>{1, 2}));
}

TEST_F(NodeReplacerTest, TheReplacedNodeStaysInTheExpression) {
    sut.replace_node(e, 1, 4);
    EXPECT_TRUE(e.nodes.contains(1));
    EXPECT_EQ(e.root, 0u);
}

TEST_F(NodeReplacerTest, AReplacementThatHoldsTheReplacedNodeKeepsItAsItsChild) {
    e.nodes.emplace(6, node{.content = node::call{.definition = negate, .children = {1}}});
    sut.replace_node(e, 1, 6);
    EXPECT_EQ(children_of(0), (std::vector<node_id>{6, 2}));
    EXPECT_EQ(children_of(6), (std::vector<node_id>{1}));
}

TEST_F(NodeReplacerTest, AReplacementNotInTheExpressionThrowsInDebug) {
    EXPECT_THROW(sut.replace_node(e, 1, 9), std::logic_error);
}

TEST_F(NodeReplacerTest, AReplacedNodeWithNoSlotThrowsInDebug) {
    EXPECT_THROW(sut.replace_node(e, 4, 5), std::logic_error);
}
