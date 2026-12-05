#include <compare>
#include <memory>
#include <vector>
#include <gtest/gtest.h>
#include "value_objects/position.hpp"

namespace {

struct PositionTest : public ::testing::Test {
    // Builds a position by its steps from the root; never called with no steps, since the root is no position.
    static std::shared_ptr<const position> at(const std::vector<size_t>& steps) {
        std::shared_ptr<const position> built = nullptr;
        for (const size_t index : steps)
            built = std::make_shared<const position>(built, index);
        return built;
    }

    // Every list of one to three steps, each 0 to 2.
    static std::vector<std::vector<size_t>> short_step_lists() {
        std::vector<std::vector<size_t>> lists;
        for (size_t first = 0; first < 3; ++first) {
            lists.push_back({first});
            for (size_t second = 0; second < 3; ++second) {
                lists.push_back({first, second});
                for (size_t third = 0; third < 3; ++third)
                    lists.push_back({first, second, third});
            }
        }
        return lists;
    }
};

}

TEST_F(PositionTest, TheConstructorKeepsTheParentAndIndex) {
    const std::shared_ptr<const position> parent = at({3});
    const position child(parent, 4);
    EXPECT_EQ(child.parent, parent);
    EXPECT_EQ(child.child_index, 4u);
}

TEST_F(PositionTest, AChildOfTheRootHasANullParent) {
    const position child(nullptr, 2);
    EXPECT_EQ(child.parent, nullptr);
}

TEST_F(PositionTest, PositionsBuiltSeparatelyWithTheSameStepsAreEqual) {
    const std::shared_ptr<const position> first = at({0, 1, 2});
    const std::shared_ptr<const position> second = at({0, 1, 2});
    EXPECT_NE(first, second);
    EXPECT_EQ(*first, *second);
}

TEST_F(PositionTest, APositionAndItselfAreEqual) {
    const std::shared_ptr<const position> only = at({2, 2});
    EXPECT_EQ(*only, *only);
    EXPECT_EQ(*only <=> *only, std::strong_ordering::equal);
}

TEST_F(PositionTest, APositionOnASharedParentEqualsOneBuiltSeparately) {
    const std::shared_ptr<const position> parent = at({0, 1});
    EXPECT_EQ(position(parent, 2), *at({0, 1, 2}));
}

TEST_F(PositionTest, SiblingsSortByIndex) {
    const std::shared_ptr<const position> parent = at({4});
    EXPECT_LT(position(parent, 0), position(parent, 1));
    EXPECT_GT(position(parent, 2), position(parent, 1));
}

TEST_F(PositionTest, APrefixSortsBeforeEveryPositionUnderIt) {
    EXPECT_LT(*at({0}), *at({0, 0}));
    EXPECT_LT(*at({0, 0}), *at({0, 0, 0}));
    EXPECT_LT(*at({1}), *at({1, 0, 7}));
}

TEST_F(PositionTest, TheTopmostDifferingStepDecidesNotTheDepth) {
    EXPECT_LT(*at({0, 9, 9}), *at({1}));
    EXPECT_LT(*at({0, 9}), *at({1, 0}));
    EXPECT_GT(*at({2, 0, 0}), *at({1, 5, 5}));
}

TEST_F(PositionTest, StepOrderMatters) {
    EXPECT_NE(*at({0, 1}), *at({1, 0}));
    EXPECT_LT(*at({0, 1}), *at({1, 0}));
}

TEST_F(PositionTest, ComparisonMatchesLexicographicOrderOfTheSteps) {
    const std::vector<std::vector<size_t>> lists = short_step_lists();
    ASSERT_EQ(lists.size(), 3u + 9u + 27u);
    for (const std::vector<size_t>& left : lists) {
        for (const std::vector<size_t>& right : lists) {
            EXPECT_EQ(*at(left) <=> *at(right), left <=> right);
            EXPECT_EQ(*at(left) == *at(right), left == right);
        }
    }
}

TEST_F(PositionTest, ComparisonIsTheSameWhetherPrefixesAreSharedOrNot) {
    const std::shared_ptr<const position> parent = at({1, 2});
    const position shared_left(parent, 0);
    const position shared_right(parent, 3);
    EXPECT_EQ(shared_left <=> shared_right, std::strong_ordering::less);
    EXPECT_EQ(shared_left <=> *at({1, 2, 3}), std::strong_ordering::less);
    EXPECT_EQ(*at({1, 2, 3}) <=> shared_left, std::strong_ordering::greater);
    EXPECT_EQ(shared_left, *at({1, 2, 0}));
}

TEST_F(PositionTest, APrefixLivesAsLongAsAPositionUnderItDoes) {
    std::shared_ptr<const position> parent = at({5, 6});
    const position child(parent, 7);
    parent = nullptr;
    EXPECT_EQ(child, *at({5, 6, 7}));
    EXPECT_EQ(child.parent->child_index, 6u);
}

TEST_F(PositionTest, APrefixNoPositionUsesIsFreed) {
    std::weak_ptr<const position> watched;
    {
        const std::shared_ptr<const position> child = at({1, 2});
        watched = child->parent;
        EXPECT_FALSE(watched.expired());
    }
    EXPECT_TRUE(watched.expired());
}

TEST_F(PositionTest, DeepPositionsCompareWithoutRecursion) {
    std::vector<size_t> steps(20000, 1);
    const std::shared_ptr<const position> first = at(steps);
    const std::shared_ptr<const position> second = at(steps);
    EXPECT_EQ(*first, *second);
    steps.back() = 2;
    EXPECT_LT(*first, *at(steps));
}
