#include <unordered_set>
#include <gtest/gtest.h>
#include "infrastructure/node_id_maker.hpp"

namespace {

struct NodeIdMakerTest : public ::testing::Test {
    node_id_maker sut;
};

}

TEST_F(NodeIdMakerTest, EveryIdIsNew) {
    std::unordered_set<node_id> made;
    for (size_t count = 0; count < 1000; ++count)
        EXPECT_TRUE(made.insert(sut.make_node_id()).second);
}
