#include <stdexcept>
#include <unordered_set>
#include <gtest/gtest.h>
#include "infrastructure/dag_column_store.hpp"

namespace {

struct DagColumnStoreTest : public ::testing::Test {
    dag_column_store sut;
    expression model{.parameter_count = 1, .roots = {}, .nodes = {}};
};

}

TEST_F(DagColumnStoreTest, NoExpressionIsKeyedUntilOneIsSet) {
    EXPECT_EQ(sut.get_keyed(), nullptr);
    sut.set_keyed(&model);
    EXPECT_EQ(sut.get_keyed(), &model);
}

TEST_F(DagColumnStoreTest, NodesAreFoundUnderTheHashTheyWereInsertedWith) {
    sut.insert_column(1, 7);
    sut.insert_column(2, 7);
    sut.insert_column(3, 8);
    EXPECT_EQ(sut.get_nodes(7), (std::unordered_set<node_id>{1, 2}));
    EXPECT_EQ(sut.get_nodes(8), (std::unordered_set<node_id>{3}));
    EXPECT_EQ(sut.get_column_count(), 3u);
}

TEST_F(DagColumnStoreTest, AHashWithNoNodeHasNone) {
    EXPECT_TRUE(sut.get_nodes(5).empty());
}

TEST_F(DagColumnStoreTest, AnErasedNodeIsFoundNoMoreAndAHashLeftEmptyHasNone) {
    sut.insert_column(1, 7);
    sut.insert_column(2, 7);
    sut.erase_column(1);
    EXPECT_EQ(sut.get_nodes(7), (std::unordered_set<node_id>{2}));
    sut.erase_column(2);
    EXPECT_TRUE(sut.get_nodes(7).empty());
    EXPECT_EQ(sut.get_column_count(), 0u);
}

#ifdef DEBUG
TEST_F(DagColumnStoreTest, ANodeInsertedTwiceIsRejected) {
    sut.insert_column(1, 7);
    EXPECT_THROW(sut.insert_column(1, 8), std::logic_error);
}
#endif

TEST_F(DagColumnStoreTest, AClearedStoreKeysNothingAndHasNoColumn) {
    sut.set_keyed(&model);
    sut.insert_column(1, 7);
    sut.clear();
    EXPECT_EQ(sut.get_keyed(), nullptr);
    EXPECT_TRUE(sut.get_nodes(7).empty());
    EXPECT_EQ(sut.get_column_count(), 0u);
    sut.insert_column(1, 8);
    EXPECT_EQ(sut.get_nodes(8), (std::unordered_set<node_id>{1}));
}
