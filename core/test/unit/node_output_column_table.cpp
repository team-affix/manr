#include <any>
#include <stdexcept>
#include <vector>
#include <gtest/gtest.h>
#include "infrastructure/node_output_column_table.hpp"

namespace {

struct NodeOutputColumnTableTest : public ::testing::Test {
    node_output_column_table sut;
    node x{.content = node::param{.index = 0}};
    node y{.content = node::param{.index = 1}};
};

}

TEST_F(NodeOutputColumnTableTest, OutputsAppendToTheNodesColumnInOrder) {
    sut.append_node_output(0, &x, std::any(1));
    sut.append_node_output(0, &x, std::any(2));
    const std::vector<std::any>& column = sut.get_node_output_column(0, &x);
    ASSERT_EQ(column.size(), 2u);
    EXPECT_EQ(std::any_cast<int>(column[0]), 1);
    EXPECT_EQ(std::any_cast<int>(column[1]), 2);
}

TEST_F(NodeOutputColumnTableTest, EachNodeHasItsOwnColumn) {
    sut.append_node_output(0, &x, std::any(1));
    sut.append_node_output(0, &y, std::any(2));
    EXPECT_EQ(sut.get_node_output_column(0, &x).size(), 1u);
    EXPECT_EQ(std::any_cast<int>(sut.get_node_output_column(0, &y)[0]), 2);
}

TEST_F(NodeOutputColumnTableTest, TheSameNodeInTwoContextsHasTwoColumns) {
    sut.append_node_output(0, &x, std::any(1));
    sut.append_node_output(1, &x, std::any(2));
    sut.append_node_output(1, &x, std::any(3));
    EXPECT_EQ(sut.get_node_output_column(0, &x).size(), 1u);
    EXPECT_EQ(sut.get_node_output_column(1, &x).size(), 2u);
}

TEST_F(NodeOutputColumnTableTest, ReadingAColumnNeverAppendedToThrows) {
    EXPECT_THROW(sut.get_node_output_column(0, &x), std::out_of_range);
}
