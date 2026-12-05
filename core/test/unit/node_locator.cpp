#include <stdexcept>
#include <gtest/gtest.h>
#include "infrastructure/node_locator.hpp"

namespace {

struct NodeLocatorTest : public ::testing::Test {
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
    EXPECT_EQ(sut.locate(&root, position{.steps = {}}), &root);
}

TEST_F(NodeLocatorTest, EachStepPicksAChildByIndex) {
    EXPECT_EQ(sut.locate(&root, position{.steps = {0}}), &x_plus_y);
    EXPECT_EQ(sut.locate(&root, position{.steps = {0, 1}}), &y);
}

TEST_F(NodeLocatorTest, TwoPositionsCanHoldTheSameNode) {
    EXPECT_EQ(sut.locate(&root, position{.steps = {0, 0}}), sut.locate(&root, position{.steps = {1}}));
}

TEST_F(NodeLocatorTest, AStepPastTheLastChildThrowsInDebug) {
    EXPECT_THROW(sut.locate(&root, position{.steps = {2}}), std::logic_error);
}

TEST_F(NodeLocatorTest, AStepBelowAParamThrowsInDebug) {
    EXPECT_THROW(sut.locate(&root, position{.steps = {1, 0}}), std::logic_error);
}
