#include <compare>
#include <map>
#include <vector>
#include <gtest/gtest.h>
#include "value_objects/position.hpp"

namespace {

struct PositionTest : public ::testing::Test {
    const position root{.last = nullptr};

    position at(const std::vector<size_t>& steps) const {
        position built = root;
        for (const size_t index : steps)
            built = built.child(index);
        return built;
    }

    // Every list of up to three steps, each 0 to 2.
    std::vector<std::vector<size_t>> all_short_step_lists() const {
        std::vector<std::vector<size_t>> lists{{}};
        for (size_t length = 0; length < 3; ++length) {
            const size_t count = lists.size();
            for (size_t index = 0; index < count; ++index) {
                if (lists[index].size() != length) continue;
                for (size_t step = 0; step < 3; ++step) {
                    std::vector<size_t> longer = lists[index];
                    longer.push_back(step);
                    lists.push_back(longer);
                }
            }
        }
        return lists;
    }
};

}

TEST_F(PositionTest, TheRootEqualsTheRoot) {
    EXPECT_EQ(root, position{.last = nullptr});
}

TEST_F(PositionTest, TheRootSortsBeforeItsChildren) {
    EXPECT_LT(root, root.child(0));
    EXPECT_NE(root, root.child(0));
}

TEST_F(PositionTest, PositionsBuiltSeparatelyWithTheSameStepsAreEqual) {
    const position first = at({0, 1, 2});
    const position second = at({0, 1, 2});
    EXPECT_NE(first.last, second.last);
    EXPECT_EQ(first, second);
}

TEST_F(PositionTest, APositionBuiltFromASharedPrefixEqualsOneBuiltSeparately) {
    const position prefix = at({0, 1});
    EXPECT_EQ(prefix.child(2), at({0, 1, 2}));
}

TEST_F(PositionTest, SiblingsSortByIndex) {
    const position prefix = at({4});
    EXPECT_LT(prefix.child(0), prefix.child(1));
    EXPECT_GT(prefix.child(2), prefix.child(1));
}

TEST_F(PositionTest, APrefixSortsBeforeEveryPositionUnderIt) {
    EXPECT_LT(at({0}), at({0, 0}));
    EXPECT_LT(at({0, 0}), at({0, 0, 0}));
    EXPECT_LT(at({1}), at({1, 0, 7}));
}

TEST_F(PositionTest, TheTopmostDifferingStepDecidesNotTheDepth) {
    EXPECT_LT(at({0, 9, 9}), at({1}));
    EXPECT_LT(at({0, 9}), at({1, 0}));
    EXPECT_GT(at({2, 0, 0}), at({1, 5, 5}));
}

TEST_F(PositionTest, StepOrderMatters) {
    EXPECT_NE(at({0, 1}), at({1, 0}));
    EXPECT_LT(at({0, 1}), at({1, 0}));
}

TEST_F(PositionTest, ComparisonMatchesLexicographicOrderOfTheSteps) {
    const std::vector<std::vector<size_t>> lists = all_short_step_lists();
    ASSERT_EQ(lists.size(), 1u + 3u + 9u + 27u);
    for (const std::vector<size_t>& left : lists) {
        for (const std::vector<size_t>& right : lists) {
            EXPECT_EQ(at(left) <=> at(right), left <=> right);
            EXPECT_EQ(at(left) == at(right), left == right);
        }
    }
}

TEST_F(PositionTest, ComparisonIsTheSameWhetherPrefixesAreSharedOrNot) {
    const position prefix = at({1, 2});
    const position shared_left = prefix.child(0);
    const position shared_right = prefix.child(3);
    EXPECT_EQ(shared_left <=> shared_right, at({1, 2, 0}) <=> at({1, 2, 3}));
    EXPECT_EQ(shared_left <=> at({1, 2, 3}), std::strong_ordering::less);
    EXPECT_EQ(at({1, 2, 3}) <=> shared_left, std::strong_ordering::greater);
}

TEST_F(PositionTest, AChildSharesItsParentsSteps) {
    const position parent = at({3, 1});
    const position child = parent.child(4);
    EXPECT_EQ(child.last->parent, parent.last);
    EXPECT_EQ(child.last->index, 4u);
    EXPECT_EQ(child.last->depth, 3u);
}

TEST_F(PositionTest, AChildOfTheRootHasNoParentStep) {
    const position child = root.child(2);
    EXPECT_EQ(child.last->parent, nullptr);
    EXPECT_EQ(child.last->depth, 1u);
}

TEST_F(PositionTest, ACopySharesTheSameSteps) {
    const position original = at({0, 1});
    const position copy = original;
    EXPECT_EQ(copy.last, original.last);
    EXPECT_EQ(copy, original);
}

TEST_F(PositionTest, APrefixLivesAsLongAsAPositionUnderItDoes) {
    position parent = at({5, 6});
    const position child = parent.child(7);
    parent = root;
    EXPECT_EQ(child, at({5, 6, 7}));
    EXPECT_EQ(child.last->parent->index, 6u);
}

TEST_F(PositionTest, AStepNoPositionUsesIsFreed) {
    std::weak_ptr<const position::step> watched;
    {
        const position child = at({1, 2});
        watched = child.last->parent;
        EXPECT_FALSE(watched.expired());
    }
    EXPECT_TRUE(watched.expired());
}

TEST_F(PositionTest, InAnOrderedMapThePositionsUnderOneAreContiguous) {
    std::map<position, int> marked;
    for (const std::vector<size_t>& steps : all_short_step_lists())
        marked.emplace(at(steps), steps.size() >= 1 && steps[0] == 1 ? 1 : 0);
    const position under = at({1});
    auto entry = marked.lower_bound(under);
    size_t inside = 0;
    for (; entry != marked.end() && entry->second == 1; ++entry)
        ++inside;
    EXPECT_EQ(inside, 1u + 3u + 9u);
    for (; entry != marked.end(); ++entry)
        EXPECT_EQ(entry->second, 0);
    EXPECT_EQ(marked.lower_bound(under)->first, under);
}

TEST_F(PositionTest, AMapFindsAPositionBuiltSeparately) {
    std::map<position, int> outputs;
    outputs.emplace(at({0, 1}), 42);
    ASSERT_NE(outputs.find(at({0, 1})), outputs.end());
    EXPECT_EQ(outputs.find(at({0, 1}))->second, 42);
    EXPECT_EQ(outputs.find(at({1, 0})), outputs.end());
}

TEST_F(PositionTest, DeepPositionsCompareWithoutRecursion) {
    std::vector<size_t> steps(20000, 1);
    const position first = at(steps);
    const position second = at(steps);
    EXPECT_EQ(first, second);
    steps.back() = 2;
    EXPECT_LT(first, at(steps));
}
