#include <any>
#include <cstddef>
#include <memory>
#include <gtest/gtest.h>
#include "infrastructure/tree_node_callable.hpp"
#include "value_objects/integer_tree.hpp"

namespace {

struct TreeNodeCallableTest : public ::testing::Test {
    tree_node_callable sut;
    record owner{.output = {}, .steps = 0, .evaluations = {}};
    size_t remaining_steps = 10;
    integer_tree empty{.node = nullptr};
    integer_tree leaf{.node = std::make_shared<const integer_tree_node>(
        integer_tree_node{.value = integer(1), .left = empty, .right = empty})};
};

}

TEST_F(TreeNodeCallableTest, PutsTheIntegerAtTheRootBetweenTheSubtrees) {
    const std::any arguments[] = {std::any(integer(7)), std::any(leaf), std::any(empty)};
    const integer_tree built = std::any_cast<integer_tree>(sut(owner, remaining_steps, arguments));
    ASSERT_NE(built.node, nullptr);
    EXPECT_EQ(built.node->value, integer(7));
    EXPECT_EQ(built.node->left, leaf);
    EXPECT_EQ(built.node->right, empty);
}

TEST_F(TreeNodeCallableTest, ChargesNoSteps) {
    const std::any arguments[] = {std::any(integer(7)), std::any(empty), std::any(empty)};
    sut(owner, remaining_steps, arguments);
    EXPECT_EQ(remaining_steps, 10u);
}
