#include <gtest/gtest.h>
#include "infrastructure/rewiring_store.hpp"

namespace {

struct RewiringStoreTest : public ::testing::Test {
    rewiring_store sut;
};

}

TEST_F(RewiringStoreTest, ANewStoreHasCountedNothing) {
    EXPECT_EQ(sut.get_rewired(), 0u);
    EXPECT_EQ(sut.get_written(), 0u);
}

TEST_F(RewiringStoreTest, EachRewiringCountsOnce) {
    sut.increment_rewired();
    sut.increment_rewired();
    sut.increment_rewired();
    EXPECT_EQ(sut.get_rewired(), 3u);
}

TEST_F(RewiringStoreTest, EachWriteCountsOnce) {
    sut.increment_written();
    sut.increment_written();
    EXPECT_EQ(sut.get_written(), 2u);
}

TEST_F(RewiringStoreTest, RewiringsCountNoWrites) {
    sut.increment_rewired();
    sut.increment_rewired();
    EXPECT_EQ(sut.get_written(), 0u);
}

TEST_F(RewiringStoreTest, WritesCountNoRewirings) {
    sut.increment_written();
    EXPECT_EQ(sut.get_rewired(), 0u);
}

TEST_F(RewiringStoreTest, InterleavedCountsAreKeptApart) {
    sut.increment_rewired();
    sut.increment_written();
    sut.increment_rewired();
    sut.increment_rewired();
    sut.increment_written();
    EXPECT_EQ(sut.get_rewired(), 3u);
    EXPECT_EQ(sut.get_written(), 2u);
}

TEST_F(RewiringStoreTest, ReadingACountLeavesItAsItIs) {
    sut.increment_rewired();
    EXPECT_EQ(sut.get_rewired(), 1u);
    EXPECT_EQ(sut.get_rewired(), 1u);
}
