#include <any>
#include <optional>
#include <gtest/gtest.h>
#include "infrastructure/loop_splitter.hpp"
#include "value_objects/integer.hpp"

namespace {

struct LoopSplitterTest : public ::testing::Test {
    loop_splitter sut;
};

}

TEST_F(LoopSplitterTest, ZeroDoesNotSplit) {
    EXPECT_FALSE(sut.split_value(std::any(integer(0))).has_value());
}

TEST_F(LoopSplitterTest, ANegativeCountDoesNotSplit) {
    EXPECT_FALSE(sut.split_value(std::any(integer(-3))).has_value());
}

TEST_F(LoopSplitterTest, APositiveCountSplitsIntoItselfAndTheCountOneLess) {
    const std::optional<recursion_value_split> split = sut.split_value(std::any(integer(4)));
    ASSERT_TRUE(split.has_value());
    ASSERT_EQ(split.value().fields.size(), 1u);
    EXPECT_EQ(std::any_cast<integer>(split.value().fields[0]), integer(4));
    ASSERT_EQ(split.value().children.size(), 1u);
    EXPECT_EQ(std::any_cast<integer>(split.value().children[0]), integer(3));
}
