#include <cstddef>
#include <set>
#include <stdexcept>
#include <vector>
#include <gtest/gtest.h>
#include "infrastructure/random_source.hpp"

namespace {

struct RandomSourceTest : public ::testing::Test {
    random_source sut{42};
};

}

TEST_F(RandomSourceTest, EveryDrawIsUnderTheBound) {
    for (size_t draw = 0; draw < 1000; ++draw)
        EXPECT_LT(sut.draw(7), 7u);
}

TEST_F(RandomSourceTest, ABoundOfOneAlwaysDrawsZero) {
    for (size_t draw = 0; draw < 100; ++draw)
        EXPECT_EQ(sut.draw(1), 0u);
}

TEST_F(RandomSourceTest, EveryNumberUnderASmallBoundIsDrawnInTime) {
    std::set<size_t> drawn;
    for (size_t draw = 0; draw < 1000; ++draw)
        drawn.insert(sut.draw(5));
    EXPECT_EQ(drawn, (std::set<size_t>{0, 1, 2, 3, 4}));
}

TEST_F(RandomSourceTest, TheSameSeedDrawsTheSameNumbers) {
    random_source repeated{42};
    for (size_t draw = 0; draw < 100; ++draw)
        EXPECT_EQ(sut.draw(1000000), repeated.draw(1000000));
}

TEST_F(RandomSourceTest, AnotherSeedDrawsOtherNumbers) {
    random_source other{43};
    std::vector<size_t> seeded;
    std::vector<size_t> other_seeded;
    for (size_t draw = 0; draw < 20; ++draw) {
        seeded.push_back(sut.draw(1000000));
        other_seeded.push_back(other.draw(1000000));
    }
    EXPECT_NE(seeded, other_seeded);
}

TEST_F(RandomSourceTest, SeededAgainItDrawsAsANewSourceOfThatSeed) {
    random_source fresh{9};
    sut.draw(1000000);
    sut.seed(9);
    for (size_t draw = 0; draw < 20; ++draw)
        EXPECT_EQ(sut.draw(1000000), fresh.draw(1000000));
}

TEST_F(RandomSourceTest, ABoundOfZeroIsRefused) {
    EXPECT_THROW(sut.draw(0), std::logic_error);
}
