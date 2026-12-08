#include <any>
#include <memory>
#include <gtest/gtest.h>
#include "infrastructure/tree_printer.hpp"
#include "value_objects/integer_tree.hpp"

namespace {

struct TreePrinterTest : public ::testing::Test {
    tree_printer sut;
    integer_tree empty{.node = nullptr};

    integer_tree make_node(integer_tree left, int value, integer_tree right) {
        return integer_tree{.node = std::make_shared<const integer_tree_node>(
                                integer_tree_node{.value = integer(value), .left = left, .right = right})};
    }
};

}

TEST_F(TreePrinterTest, PrintsTheEmptyTreeAsADot) {
    EXPECT_EQ(sut(std::any(empty)), ".");
}

TEST_F(TreePrinterTest, PrintsANodeAsItsLeftValueAndRightInParentheses) {
    EXPECT_EQ(sut(std::any(make_node(empty, 2, make_node(empty, -5, empty)))), "(. 2 (. -5 .))");
}
