#include <memory>
#include <vector>
#include <gtest/gtest.h>
#include "infrastructure/position_pool.hpp"

namespace {

struct PositionPoolTest : public ::testing::Test {
    position_pool sut;

    std::shared_ptr<const position> at(const std::vector<size_t>& steps) {
        std::shared_ptr<const position> built = nullptr;
        for (const size_t index : steps)
            built = sut.make_position(built, index);
        return built;
    }
};

}

TEST_F(PositionPoolTest, APositionKeepsItsParentAndChildIndex) {
    const std::shared_ptr<const position> parent = sut.make_position(nullptr, 3);
    const std::shared_ptr<const position> child = sut.make_position(parent, 4);
    EXPECT_EQ(child->parent, parent);
    EXPECT_EQ(child->child_index, 4u);
    EXPECT_EQ(parent->parent, nullptr);
}

TEST_F(PositionPoolTest, MakingTheSamePositionTwiceGivesOnePosition) {
    const std::shared_ptr<const position> parent = sut.make_position(nullptr, 0);
    const std::shared_ptr<const position> first = sut.make_position(parent, 1);
    const std::shared_ptr<const position> second = sut.make_position(parent, 1);
    EXPECT_EQ(first, second);
    EXPECT_EQ(sut.size(), 2u);
}

TEST_F(PositionPoolTest, PositionsBuiltSeparatelyWithTheSameStepsAreOneObject) {
    const std::shared_ptr<const position> first = at({0, 1, 2});
    const std::shared_ptr<const position> second = at({0, 1, 2});
    EXPECT_EQ(first, second);
    EXPECT_EQ(sut.size(), 3u);
}

TEST_F(PositionPoolTest, ADifferentIndexOrParentGivesADifferentPosition) {
    const std::shared_ptr<const position> zero = sut.make_position(nullptr, 0);
    const std::shared_ptr<const position> one = sut.make_position(nullptr, 1);
    EXPECT_NE(zero, one);
    EXPECT_NE(sut.make_position(zero, 0), sut.make_position(one, 0));
}

TEST_F(PositionPoolTest, StepOrderMatters) {
    EXPECT_NE(at({0, 1}), at({1, 0}));
}

TEST_F(PositionPoolTest, EqualPositionsCompareEqualAsValues) {
    const std::shared_ptr<const position> first = at({2, 5});
    const std::shared_ptr<const position> second = at({2, 5});
    EXPECT_EQ(*first, *second);
    EXPECT_NE(*at({2, 5}), *at({2, 6}));
}

TEST_F(PositionPoolTest, APositionLeavesThePoolWhenItsLastHolderLetsGo) {
    {
        const std::shared_ptr<const position> only = sut.make_position(nullptr, 7);
        EXPECT_EQ(sut.size(), 1u);
    }
    EXPECT_EQ(sut.size(), 0u);
}

TEST_F(PositionPoolTest, ACopyKeepsAPositionInThePool) {
    std::shared_ptr<const position> copy;
    {
        const std::shared_ptr<const position> original = sut.make_position(nullptr, 7);
        copy = original;
    }
    EXPECT_EQ(sut.size(), 1u);
    EXPECT_EQ(sut.make_position(nullptr, 7), copy);
}

TEST_F(PositionPoolTest, AChildKeepsItsParentAlive) {
    std::shared_ptr<const position> parent = sut.make_position(nullptr, 5);
    const std::shared_ptr<const position> child = sut.make_position(parent, 6);
    const position* parent_address = parent.get();
    parent = nullptr;
    EXPECT_EQ(sut.size(), 2u);
    EXPECT_EQ(sut.make_position(nullptr, 5).get(), parent_address);
}

TEST_F(PositionPoolTest, ReleasingTheDeepestPositionReleasesEveryPrefixOnlyItHeld) {
    {
        const std::shared_ptr<const position> deep = at({1, 2, 3, 4});
        EXPECT_EQ(sut.size(), 4u);
    }
    EXPECT_EQ(sut.size(), 0u);
}

TEST_F(PositionPoolTest, AReleasedPrefixStillHeldElsewhereStays) {
    const std::shared_ptr<const position> kept = at({1, 2});
    {
        const std::shared_ptr<const position> deeper = at({1, 2, 3, 4});
        EXPECT_EQ(sut.size(), 4u);
    }
    EXPECT_EQ(sut.size(), 2u);
    EXPECT_EQ(at({1, 2}), kept);
}

TEST_F(PositionPoolTest, SiblingsShareTheirParent) {
    const std::shared_ptr<const position> parent = at({3});
    const std::shared_ptr<const position> left = sut.make_position(parent, 0);
    const std::shared_ptr<const position> right = sut.make_position(parent, 1);
    EXPECT_EQ(left->parent, right->parent);
    EXPECT_EQ(sut.size(), 3u);
}

TEST_F(PositionPoolTest, APositionMadeAgainAfterReleaseIsANewEntry) {
    sut.make_position(nullptr, 9);
    EXPECT_EQ(sut.size(), 0u);
    const std::shared_ptr<const position> again = sut.make_position(nullptr, 9);
    EXPECT_EQ(sut.size(), 1u);
    EXPECT_EQ(again->child_index, 9u);
}

TEST_F(PositionPoolTest, TwoPoolsDoNotShare) {
    position_pool other;
    const std::shared_ptr<const position> mine = sut.make_position(nullptr, 1);
    const std::shared_ptr<const position> theirs = other.make_position(nullptr, 1);
    EXPECT_NE(mine, theirs);
    EXPECT_EQ(sut.size(), 1u);
    EXPECT_EQ(other.size(), 1u);
}

TEST_F(PositionPoolTest, ManyPositionsAllLeaveWhenReleased) {
    {
        std::vector<std::shared_ptr<const position>> held;
        for (size_t first = 0; first < 10; ++first)
            for (size_t second = 0; second < 10; ++second)
                held.push_back(at({first, second}));
        EXPECT_EQ(sut.size(), 10u + 100u);
    }
    EXPECT_EQ(sut.size(), 0u);
}

TEST_F(PositionPoolTest, ADeepChainIsBuiltSharedAndReleased) {
    {
        const std::vector<size_t> steps(5000, 1);
        const std::shared_ptr<const position> first = at(steps);
        const std::shared_ptr<const position> second = at(steps);
        EXPECT_EQ(first, second);
        EXPECT_EQ(sut.size(), 5000u);
    }
    EXPECT_EQ(sut.size(), 0u);
}
