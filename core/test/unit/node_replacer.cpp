#include <memory>
#include <stdexcept>
#include <variant>
#include <gtest/gtest.h>
#include "infrastructure/node_replacer.hpp"

namespace {

// e: 0 = and(1, 2), 1 = param 0, 2 = not(3), 3 = param 1; 4 = param 0 and 5 = true(), both unplaced.
struct NodeReplacerTest : public ::testing::Test {
    node_replacer sut;

    std::shared_ptr<const function_definition> and_definition = std::make_shared<const function_definition>(
        function_definition{.name = "and", .parameter_count = 2, .callable = {}, .expression = nullptr});
    std::shared_ptr<const function_definition> not_definition = std::make_shared<const function_definition>(
        function_definition{.name = "not", .parameter_count = 1, .callable = {}, .expression = nullptr});
    std::shared_ptr<const function_definition> true_definition = std::make_shared<const function_definition>(
        function_definition{.name = "true", .parameter_count = 0, .callable = {}, .expression = nullptr});
    expression e{.parameter_count = 2,
                 .roots = {0},
                 .nodes = {{0, node{.content = node::call{.definition = and_definition, .children = {1, 2}}}},
                           {1, node{.content = node::param{.index = 0}}},
                           {2, node{.content = node::call{.definition = not_definition, .children = {3}}}},
                           {3, node{.content = node::param{.index = 1}}},
                           {4, node{.content = node::param{.index = 0}}},
                           {5, node{.content = node::call{.definition = true_definition, .children = {}}}}}};

    const std::vector<node_id>& children_of(node_id id) const {
        return std::get<node::call>(e.nodes.at(id).content).children;
    }
};

}

TEST_F(NodeReplacerTest, ReplacingTheRootMakesTheReplacementTheRoot) {
    sut.replace_node(e, 0, 4);
    EXPECT_EQ(e.roots, (std::vector<node_id>{4}));
}

TEST_F(NodeReplacerTest, ReplacingALaterRootLeavesTheOthersInPlace) {
    e.roots.push_back(3);
    sut.replace_node(e, 3, 5);
    EXPECT_EQ(e.roots, (std::vector<node_id>{0, 5}));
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
    EXPECT_EQ(e.roots, (std::vector<node_id>{0}));
}

TEST_F(NodeReplacerTest, AReplacementThatHoldsTheReplacedNodeKeepsItAsItsChild) {
    e.nodes.emplace(6, node{.content = node::call{.definition = not_definition, .children = {1}}});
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
