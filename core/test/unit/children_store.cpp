#include <gtest/gtest.h>
#include "infrastructure/children_store.hpp"

namespace {

struct ChildrenStoreTest : public ::testing::Test {
    children_store sut;
};

}

TEST_F(ChildrenStoreTest, ANodeHasNoChildrenUntilOneIsAdded) {
    EXPECT_TRUE(sut.get_children(4).empty());
}

TEST_F(ChildrenStoreTest, ChildrenAreKeptPerNodeInTheOrderAdded) {
    sut.add_child(4, 2);
    sut.add_child(5, 0);
    sut.add_child(4, 1);
    EXPECT_EQ(sut.get_children(4), (std::vector<size_t>{2, 1}));
    EXPECT_EQ(sut.get_children(5), (std::vector<size_t>{0}));
}
