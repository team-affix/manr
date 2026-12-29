#include <set>
#include <gtest/gtest.h>
#include "infrastructure/id_maker.hpp"

namespace {

struct IdMakerTest : public ::testing::Test {
    id_maker sut;
};

}

TEST_F(IdMakerTest, TheFirstIdIsZero) {
    EXPECT_EQ(sut.make_id(), 0u);
}

TEST_F(IdMakerTest, EachIdFollowsTheLast) {
    sut.make_id();
    EXPECT_EQ(sut.make_id(), 1u);
    EXPECT_EQ(sut.make_id(), 2u);
}

TEST_F(IdMakerTest, NoIdIsEverMadeTwice) {
    std::set<node_id> made;
    for (int made_count = 0; made_count < 1000; ++made_count)
        EXPECT_TRUE(made.insert(sut.make_id()).second);
}

TEST_F(IdMakerTest, TwoMakersCountIndependently) {
    id_maker other;
    sut.make_id();
    sut.make_id();
    EXPECT_EQ(other.make_id(), 0u);
    EXPECT_EQ(sut.make_id(), 2u);
}

TEST_F(IdMakerTest, TheNextIdIsTheOneMadeNext) {
    sut.make_id();
    EXPECT_EQ(sut.get_next_id(), 1u);
    EXPECT_EQ(sut.make_id(), 1u);
}

TEST_F(IdMakerTest, IdsAreMadeFromTheNextIdSet) {
    sut.make_id();
    sut.make_id();
    sut.set_next_id(1);
    EXPECT_EQ(sut.make_id(), 1u);
    EXPECT_EQ(sut.make_id(), 2u);
}
