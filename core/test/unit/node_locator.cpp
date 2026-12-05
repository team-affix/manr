#include <stdexcept>
#include <memory>
#include <vector>
#include <gtest/gtest.h>
#include "infrastructure/node_position_pool.hpp"
#include "infrastructure/node_locator.hpp"

namespace {

struct NodeLocatorTest : public ::testing::Test {
    node_position_pool positions;
    std::shared_ptr<const node_position> at(const std::vector<size_t>& steps) {
        std::shared_ptr<const node_position> built = nullptr;
        for (const size_t index : steps)
            built = positions.make_node_position(built, index);
        return built;
    }
    node_locator sut;
    function_definition add{
        .name = "add",
        .signature = {.parameter_types = {}, .return_type = typeid(int)},
        .implementation = function_definition::primitive(),
    };
    node x{.content = node::param{.index = 0}};
    node y{.content = node::param{.index = 1}};
    node x_plus_y{.content = node::call{.definition = &add, .children = {&x, &y}}};
    node root{.content = node::call{.definition = &add, .children = {&x_plus_y, &x}}};
};

}

TEST_F(NodeLocatorTest, TheEmptyPositionIsTheRootItself) {
    EXPECT_EQ(sut.locate(&root, at({})), &root);
}

TEST_F(NodeLocatorTest, EachStepPicksAChildByIndex) {
    EXPECT_EQ(sut.locate(&root, at({0})), &x_plus_y);
    EXPECT_EQ(sut.locate(&root, at({0, 1})), &y);
}

TEST_F(NodeLocatorTest, TwoPositionsCanHoldTheSameNode) {
    EXPECT_EQ(sut.locate(&root, at({0, 0})), sut.locate(&root, at({1})));
}

TEST_F(NodeLocatorTest, AStepPastTheLastChildThrowsInDebug) {
    EXPECT_THROW(sut.locate(&root, at({2})), std::logic_error);
}

TEST_F(NodeLocatorTest, AStepBelowAParamThrowsInDebug) {
    EXPECT_THROW(sut.locate(&root, at({1, 0})), std::logic_error);
}

TEST_F(NodeLocatorTest, APositionBuiltFromASharedPrefixFindsTheSameNode) {
    const std::shared_ptr<const node_position> prefix = at({0});
    EXPECT_EQ(sut.locate(&root, positions.make_node_position(prefix, 1)), &y);
    EXPECT_EQ(sut.locate(&root, positions.make_node_position(prefix, 0)), &x);
}

TEST_F(NodeLocatorTest, ADeepPositionIsFollowedToTheBottom) {
    function_definition wrap{
        .name = "wrap",
        .signature = {.parameter_types = {typeid(int)}, .return_type = typeid(int)},
        .implementation = function_definition::primitive(),
    };
    std::vector<node> chain(5000, node{.content = node::param{.index = 0}});
    for (size_t index = 1; index < chain.size(); ++index)
        chain[index] = node{.content = node::call{.definition = &wrap, .children = {&chain[index - 1]}}};
    EXPECT_EQ(sut.locate(&chain.back(), at(std::vector<size_t>(chain.size() - 1, 0))), &chain.front());
}
