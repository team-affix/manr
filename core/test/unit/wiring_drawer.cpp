#include <cstddef>
#include <set>
#include <vector>
#include <gtest/gtest.h>
#include "infrastructure/wiring_drawer.hpp"

namespace {

using wirings_t = std::vector<std::vector<size_t>>;

struct WiringDrawerTest : public ::testing::Test {
    wiring_drawer sut;
};

}

TEST_F(WiringDrawerTest, EveryWiringIsListedInCountingOrderWhenTheyFitUnderTheMost) {
    EXPECT_EQ(sut.draw_wirings(2, 2, 4), (wirings_t{{0, 0}, {1, 0}, {0, 1}, {1, 1}}));
}

TEST_F(WiringDrawerTest, AnInputMayBeWiredToSeveralParams) {
    EXPECT_EQ(sut.draw_wirings(3, 1, 50), (wirings_t{{0, 0, 0}}));
}

TEST_F(WiringDrawerTest, AFunctionOfNoParamsHasOneWiring) {
    EXPECT_EQ(sut.draw_wirings(0, 3, 50), (wirings_t{{}}));
}

TEST_F(WiringDrawerTest, NoInputsForSomeParamsMeansNoWiring) {
    EXPECT_EQ(sut.draw_wirings(2, 0, 50), wirings_t{});
}

TEST_F(WiringDrawerTest, AMostOfZeroMeansNoWiring) {
    EXPECT_EQ(sut.draw_wirings(1, 3, 0), wirings_t{});
}

TEST_F(WiringDrawerTest, PastTheMostTheWiringsAreSpreadByAStrideSharingNoFactorWithTheInputCount) {
    // Nine wirings, two asked for: the stride 4 shares none with 3, so the ranks are 0 and 4.
    EXPECT_EQ(sut.draw_wirings(2, 3, 2), (wirings_t{{0, 0}, {1, 1}}));
}

TEST_F(WiringDrawerTest, AStrideSharingAFactorWithTheInputCountIsMadeSmaller) {
    // Sixteen wirings, four asked for: the stride 4 shares 2 with 4, so it is 3, and the ranks are 0, 3, 6 and 9.
    EXPECT_EQ(sut.draw_wirings(2, 4, 4), (wirings_t{{0, 0}, {3, 0}, {2, 1}, {1, 2}}));
}

TEST_F(WiringDrawerTest, ExactlyTheMostDistinctOnesAreListedEvenWhenFarMoreExist) {
    const wirings_t drawn = sut.draw_wirings(22, 20, 50);
    EXPECT_EQ(drawn.size(), 50u);
    for (const std::vector<size_t>& wiring : drawn) EXPECT_EQ(wiring.size(), 22u);
    EXPECT_EQ(std::set<std::vector<size_t>>(drawn.begin(), drawn.end()).size(), 50u);
}

TEST_F(WiringDrawerTest, ASizeThatWouldOverflowIsStillPastTheMost) {
    const wirings_t drawn = sut.draw_wirings(64, 1000, 3);
    EXPECT_EQ(drawn.size(), 3u);
    EXPECT_EQ(std::set<std::vector<size_t>>(drawn.begin(), drawn.end()).size(), 3u);
}

TEST_F(WiringDrawerTest, TheSameArgumentsGiveTheSameWirings) {
    EXPECT_EQ(sut.draw_wirings(5, 7, 30), sut.draw_wirings(5, 7, 30));
}
