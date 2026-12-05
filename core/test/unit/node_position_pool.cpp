#include <memory>
#include <vector>
#include <gtest/gtest.h>
#include "infrastructure/node_position_pool.hpp"

namespace {

struct NodePositionPoolTest : public ::testing::Test {
    node_position_pool sut;

    std::shared_ptr<const node_position> at(const std::vector<size_t>& steps) {
        std::shared_ptr<const node_position> built = nullptr;
        for (const size_t index : steps)
            built = sut.make_node_position(built, index);
        return built;
    }
};

}

TEST_F(NodePositionPoolTest, APositionKeepsItsParentAndChildIndex) {
    const std::shared_ptr<const node_position> parent = sut.make_node_position(nullptr, 3);
    const std::shared_ptr<const node_position> child = sut.make_node_position(parent, 4);
    EXPECT_EQ(child->parent, parent);
    EXPECT_EQ(child->child_index, 4u);
    EXPECT_EQ(parent->parent, nullptr);
}

TEST_F(NodePositionPoolTest, MakingTheSamePositionTwiceGivesOnePosition) {
    const std::shared_ptr<const node_position> parent = sut.make_node_position(nullptr, 0);
    const std::shared_ptr<const node_position> first = sut.make_node_position(parent, 1);
    const std::shared_ptr<const node_position> second = sut.make_node_position(parent, 1);
    EXPECT_EQ(first, second);
    EXPECT_EQ(sut.size(), 2u);
}

TEST_F(NodePositionPoolTest, PositionsBuiltSeparatelyWithTheSameStepsAreOneObject) {
    const std::shared_ptr<const node_position> first = at({0, 1, 2});
    const std::shared_ptr<const node_position> second = at({0, 1, 2});
    EXPECT_EQ(first, second);
    EXPECT_EQ(sut.size(), 3u);
}

TEST_F(NodePositionPoolTest, ADifferentIndexOrParentGivesADifferentPosition) {
    const std::shared_ptr<const node_position> zero = sut.make_node_position(nullptr, 0);
    const std::shared_ptr<const node_position> one = sut.make_node_position(nullptr, 1);
    EXPECT_NE(zero, one);
    EXPECT_NE(sut.make_node_position(zero, 0), sut.make_node_position(one, 0));
}

TEST_F(NodePositionPoolTest, StepOrderMatters) {
    EXPECT_NE(at({0, 1}), at({1, 0}));
}

TEST_F(NodePositionPoolTest, EqualPositionsCompareEqualAsValues) {
    const std::shared_ptr<const node_position> first = at({2, 5});
    const std::shared_ptr<const node_position> second = at({2, 5});
    EXPECT_EQ(*first, *second);
    EXPECT_NE(*at({2, 5}), *at({2, 6}));
}

TEST_F(NodePositionPoolTest, APositionLeavesThePoolWhenItsLastHolderLetsGo) {
    {
        const std::shared_ptr<const node_position> only = sut.make_node_position(nullptr, 7);
        EXPECT_EQ(sut.size(), 1u);
    }
    EXPECT_EQ(sut.size(), 0u);
}

TEST_F(NodePositionPoolTest, ACopyKeepsAPositionInThePool) {
    std::shared_ptr<const node_position> copy;
    {
        const std::shared_ptr<const node_position> original = sut.make_node_position(nullptr, 7);
        copy = original;
    }
    EXPECT_EQ(sut.size(), 1u);
    EXPECT_EQ(sut.make_node_position(nullptr, 7), copy);
}

TEST_F(NodePositionPoolTest, AChildKeepsItsParentAlive) {
    std::shared_ptr<const node_position> parent = sut.make_node_position(nullptr, 5);
    const std::shared_ptr<const node_position> child = sut.make_node_position(parent, 6);
    const node_position* parent_address = parent.get();
    parent = nullptr;
    EXPECT_EQ(sut.size(), 2u);
    EXPECT_EQ(sut.make_node_position(nullptr, 5).get(), parent_address);
}

TEST_F(NodePositionPoolTest, ReleasingTheDeepestPositionReleasesEveryPrefixOnlyItHeld) {
    {
        const std::shared_ptr<const node_position> deep = at({1, 2, 3, 4});
        EXPECT_EQ(sut.size(), 4u);
    }
    EXPECT_EQ(sut.size(), 0u);
}

TEST_F(NodePositionPoolTest, AReleasedPrefixStillHeldElsewhereStays) {
    const std::shared_ptr<const node_position> kept = at({1, 2});
    {
        const std::shared_ptr<const node_position> deeper = at({1, 2, 3, 4});
        EXPECT_EQ(sut.size(), 4u);
    }
    EXPECT_EQ(sut.size(), 2u);
    EXPECT_EQ(at({1, 2}), kept);
}

TEST_F(NodePositionPoolTest, SiblingsShareTheirParent) {
    const std::shared_ptr<const node_position> parent = at({3});
    const std::shared_ptr<const node_position> left = sut.make_node_position(parent, 0);
    const std::shared_ptr<const node_position> right = sut.make_node_position(parent, 1);
    EXPECT_EQ(left->parent, right->parent);
    EXPECT_EQ(sut.size(), 3u);
}

TEST_F(NodePositionPoolTest, APositionMadeAgainAfterReleaseIsANewEntry) {
    sut.make_node_position(nullptr, 9);
    EXPECT_EQ(sut.size(), 0u);
    const std::shared_ptr<const node_position> again = sut.make_node_position(nullptr, 9);
    EXPECT_EQ(sut.size(), 1u);
    EXPECT_EQ(again->child_index, 9u);
}

TEST_F(NodePositionPoolTest, TwoPoolsDoNotShare) {
    node_position_pool other;
    const std::shared_ptr<const node_position> mine = sut.make_node_position(nullptr, 1);
    const std::shared_ptr<const node_position> theirs = other.make_node_position(nullptr, 1);
    EXPECT_NE(mine, theirs);
    EXPECT_EQ(sut.size(), 1u);
    EXPECT_EQ(other.size(), 1u);
}

TEST_F(NodePositionPoolTest, ManyPositionsAllLeaveWhenReleased) {
    {
        std::vector<std::shared_ptr<const node_position>> held;
        for (size_t first = 0; first < 10; ++first)
            for (size_t second = 0; second < 10; ++second)
                held.push_back(at({first, second}));
        EXPECT_EQ(sut.size(), 10u + 100u);
    }
    EXPECT_EQ(sut.size(), 0u);
}

TEST_F(NodePositionPoolTest, ADeepChainIsBuiltSharedAndReleased) {
    {
        const std::vector<size_t> steps(5000, 1);
        const std::shared_ptr<const node_position> first = at(steps);
        const std::shared_ptr<const node_position> second = at(steps);
        EXPECT_EQ(first, second);
        EXPECT_EQ(sut.size(), 5000u);
    }
    EXPECT_EQ(sut.size(), 0u);
}
