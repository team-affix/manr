#include <any>
#include <cstddef>
#include <memory>
#include <gtest/gtest.h>
#include "infrastructure/tree_right_callable.hpp"
#include "value_objects/integer_tree.hpp"

namespace {

struct TreeRightCallableTest : public ::testing::Test {
    tree_right_callable sut;
    record owner{.output = {}, .steps = 0, .evaluations = {}};
    size_t remaining_steps = 10;
    integer_tree empty{.node = nullptr};
    integer_tree right{.node = std::make_shared<const integer_tree_node>(
        integer_tree_node{.value = integer(1), .left = empty, .right = empty})};
    integer_tree left{.node = std::make_shared<const integer_tree_node>(
        integer_tree_node{.value = integer(2), .left = empty, .right = empty})};

    integer_tree call(integer_tree tree) {
        const std::any arguments[] = {std::any(tree)};
        return std::any_cast<integer_tree>(sut(owner, remaining_steps, arguments));
    }
};

}

TEST_F(TreeRightCallableTest, GivesTheRightSubtree) {
    EXPECT_EQ(call(integer_tree{.node = std::make_shared<const integer_tree_node>(
                  integer_tree_node{.value = integer(3), .left = left, .right = right})}),
              right);
}

TEST_F(TreeRightCallableTest, GivesTheEmptyTreeForTheEmptyTree) {
    EXPECT_EQ(call(empty).node, nullptr);
}
