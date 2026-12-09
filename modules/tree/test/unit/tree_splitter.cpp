#include <any>
#include <memory>
#include <optional>
#include <gtest/gtest.h>
#include "infrastructure/tree_splitter.hpp"
#include "value_objects/integer_tree.hpp"

namespace {

struct TreeSplitterTest : public ::testing::Test {
    tree_splitter sut;
    integer_tree empty{.node = nullptr};
    integer_tree leaf{.node = std::make_shared<const integer_tree_node>(
        integer_tree_node{.value = integer(1), .left = empty, .right = empty})};
};

}

TEST_F(TreeSplitterTest, TheEmptyTreeDoesNotSplit) {
    EXPECT_FALSE(sut.split_value(std::any(empty)).has_value());
}

TEST_F(TreeSplitterTest, ANodeSplitsIntoItsIntegerAndItsLeftAndRightSubtrees) {
    const integer_tree tree{.node = std::make_shared<const integer_tree_node>(
        integer_tree_node{.value = integer(5), .left = leaf, .right = empty})};
    const std::optional<recursion_value_split> split = sut.split_value(std::any(tree));
    ASSERT_TRUE(split.has_value());
    ASSERT_EQ(split.value().fields.size(), 1u);
    EXPECT_EQ(std::any_cast<integer>(split.value().fields[0]), integer(5));
    ASSERT_EQ(split.value().children.size(), 2u);
    EXPECT_EQ(std::any_cast<integer_tree>(split.value().children[0]), leaf);
    EXPECT_EQ(std::any_cast<integer_tree>(split.value().children[1]), empty);
}
