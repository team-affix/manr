#include <any>
#include <cstddef>
#include <memory>
#include <gtest/gtest.h>
#include "infrastructure/tree_value_callable.hpp"
#include "value_objects/integer_tree.hpp"

namespace {

struct TreeValueCallableTest : public ::testing::Test {
    tree_value_callable sut;
    record owner{.output = {}, .steps = 0, .evaluations = {}};
    size_t remaining_steps = 10;
    integer_tree empty{.node = nullptr};

    integer call(integer_tree tree) {
        const std::any arguments[] = {std::any(tree)};
        return std::any_cast<integer>(sut(owner, remaining_steps, arguments));
    }
};

}

TEST_F(TreeValueCallableTest, GivesTheRootInteger) {
    EXPECT_EQ(call(integer_tree{.node = std::make_shared<const integer_tree_node>(
                  integer_tree_node{.value = integer(-4), .left = empty, .right = empty})}),
              integer(-4));
}

TEST_F(TreeValueCallableTest, GivesZeroForTheEmptyTree) {
    EXPECT_EQ(call(empty), integer(0));
}
