#include <gtest/gtest.h>
#include "infrastructure/size_suffix_store.hpp"

namespace {

struct SizeSuffixStoreTest : public ::testing::Test {
    size_suffix_store sut;
};

}

TEST_F(SizeSuffixStoreTest, ANodeIsRewardedTheSmallestSizeFromTheMoveItWasReachedIn) {
    sut.add_size(10);
    sut.mark_node(1);
    sut.add_size(7);
    sut.mark_node(2);
    sut.add_size(9);
    EXPECT_EQ(sut.get_value_delta(1), -7.0);
    EXPECT_EQ(sut.get_value_delta(2), -9.0);
}

TEST_F(SizeSuffixStoreTest, AnUnmarkedNodeAndTheEpisodeAreRewardedTheSmallestSizeOfAll) {
    sut.add_size(10);
    sut.add_size(7);
    sut.add_size(9);
    EXPECT_EQ(sut.get_value_delta(5), -7.0);
    EXPECT_EQ(sut.value(), -7.0);
}

TEST_F(SizeSuffixStoreTest, ANodeMarkedAfterTheLastSizeIsRewardedTheLastSize) {
    sut.add_size(10);
    sut.add_size(7);
    sut.add_size(9);
    sut.mark_node(1);
    EXPECT_EQ(sut.get_value_delta(1), -9.0);
}

TEST_F(SizeSuffixStoreTest, AClearedStoreForgetsSizesAndMarks) {
    sut.add_size(3);
    sut.mark_node(1);
    sut.add_size(8);
    sut.clear();
    sut.add_size(5);
    sut.add_size(6);
    EXPECT_EQ(sut.get_value_delta(1), -5.0);
    EXPECT_EQ(sut.value(), -5.0);
}
