#include <any>
#include <memory>
#include <gtest/gtest.h>
#include "infrastructure/tree_comparer.hpp"
#include "value_objects/integer_tree.hpp"

namespace {

struct TreeComparerTest : public ::testing::Test {
    tree_comparer sut;
    integer_tree empty{.node = nullptr};

    integer_tree make_node(integer_tree left, int value, integer_tree right) {
        return integer_tree{.node = std::make_shared<const integer_tree_node>(
                                integer_tree_node{.value = integer(value), .left = left, .right = right})};
    }
};

}

TEST_F(TreeComparerTest, TwoEmptyTreesAreEqual) {
    EXPECT_TRUE(sut(std::any(empty), std::any(empty)));
}

TEST_F(TreeComparerTest, TreesBuiltApartWithTheSameNodesAreEqual) {
    EXPECT_TRUE(sut(std::any(make_node(make_node(empty, 1, empty), 2, empty)),
                    std::any(make_node(make_node(empty, 1, empty), 2, empty))));
}

TEST_F(TreeComparerTest, TheEmptyTreeIsNotANode) {
    EXPECT_FALSE(sut(std::any(empty), std::any(make_node(empty, 0, empty))));
}

TEST_F(TreeComparerTest, TreesDifferingInOneValueAreNotEqual) {
    EXPECT_FALSE(sut(std::any(make_node(empty, 2, make_node(empty, 3, empty))),
                     std::any(make_node(empty, 2, make_node(empty, 4, empty)))));
}

TEST_F(TreeComparerTest, MirroredTreesAreNotEqual) {
    EXPECT_FALSE(sut(std::any(make_node(make_node(empty, 1, empty), 2, empty)),
                     std::any(make_node(empty, 2, make_node(empty, 1, empty)))));
}
