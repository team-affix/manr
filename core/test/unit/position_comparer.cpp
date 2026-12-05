#include <map>
#include <memory>
#include <vector>
#include <gtest/gtest.h>
#include "infrastructure/position_comparer.hpp"

namespace {

struct PositionComparerTest : public ::testing::Test {
    position_comparer sut;

    static std::shared_ptr<const position> at(const std::vector<size_t>& steps) {
        std::shared_ptr<const position> built = nullptr;
        for (const size_t index : steps)
            built = std::make_shared<const position>(built, index);
        return built;
    }
};

}

TEST_F(PositionComparerTest, TheRootIsNotBeforeItself) {
    EXPECT_FALSE(sut(nullptr, nullptr));
}

TEST_F(PositionComparerTest, TheRootIsBeforeEveryPosition) {
    EXPECT_TRUE(sut(nullptr, at({0})));
    EXPECT_FALSE(sut(at({0}), nullptr));
}

TEST_F(PositionComparerTest, PositionsAreOrderedByTheirStepsNotTheirAddresses) {
    EXPECT_TRUE(sut(at({0, 1}), at({1})));
    EXPECT_FALSE(sut(at({1}), at({0, 1})));
    EXPECT_FALSE(sut(at({0, 1}), at({0, 1})));
}

TEST_F(PositionComparerTest, AMapFindsAPositionBuiltSeparately) {
    std::map<std::shared_ptr<const position>, int, position_comparer> outputs;
    outputs.emplace(at({0, 1}), 42);
    outputs.emplace(nullptr, 7);
    ASSERT_NE(outputs.find(at({0, 1})), outputs.end());
    EXPECT_EQ(outputs.find(at({0, 1}))->second, 42);
    EXPECT_EQ(outputs.find(nullptr)->second, 7);
    EXPECT_EQ(outputs.find(at({1, 0})), outputs.end());
}

TEST_F(PositionComparerTest, InAMapThePositionsUnderOneAreContiguous) {
    std::map<std::shared_ptr<const position>, bool, position_comparer> under_one;
    under_one.emplace(nullptr, false);
    for (size_t first = 0; first < 3; ++first) {
        under_one.emplace(at({first}), first == 1);
        for (size_t second = 0; second < 3; ++second) {
            under_one.emplace(at({first, second}), first == 1);
            for (size_t third = 0; third < 3; ++third)
                under_one.emplace(at({first, second, third}), first == 1);
        }
    }
    auto entry = under_one.lower_bound(at({1}));
    size_t inside = 0;
    for (; entry != under_one.end() && entry->second; ++entry)
        ++inside;
    EXPECT_EQ(inside, 1u + 3u + 9u);
    for (; entry != under_one.end(); ++entry)
        EXPECT_FALSE(entry->second);
}
