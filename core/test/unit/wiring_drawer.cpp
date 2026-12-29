#include <cstddef>
#include <vector>
#include <gmock/gmock.h>
#include <gtest/gtest.h>
#include "infrastructure/wiring_drawer.hpp"

namespace {

using ::testing::_;
using ::testing::NiceMock;
using ::testing::Return;

using ranks_t = std::vector<size_t>;
using wirings_t = std::vector<std::vector<size_t>>;

struct MockSpreadRanks {
    MOCK_METHOD(ranks_t, spread_ranks, (size_t, size_t, size_t), (const));
};

// By default the ranks spread are 0 and 4.
struct WiringDrawerTest : public ::testing::Test {
    NiceMock<MockSpreadRanks> spread_ranks;
    wiring_drawer<NiceMock<MockSpreadRanks>> sut{spread_ranks};

    void SetUp() override {
        ON_CALL(spread_ranks, spread_ranks(_, _, _)).WillByDefault(Return(ranks_t{0, 4}));
    }
};

}

TEST_F(WiringDrawerTest, TheRanksAreSpreadThroughTheCountOfEveryWiringUpToTheMostWithTheInputCountAsFirstRadix) {
    EXPECT_CALL(spread_ranks, spread_ranks(9, 2, 3)).WillOnce(Return(ranks_t{0, 4}));
    sut.draw_wirings(2, 3, 2);
}

TEST_F(WiringDrawerTest, ARankIsReadInTheBaseOfTheInputCountWithTheFirstParamFastest) {
    EXPECT_EQ(sut.draw_wirings(2, 3, 2), (wirings_t{{0, 0}, {1, 1}}));
}

TEST_F(WiringDrawerTest, TheWiringsAreInTheOrderOfTheRanksSpread) {
    ON_CALL(spread_ranks, spread_ranks(_, _, _)).WillByDefault(Return(ranks_t{0, 3, 6, 9}));
    EXPECT_EQ(sut.draw_wirings(2, 4, 4), (wirings_t{{0, 0}, {3, 0}, {2, 1}, {1, 2}}));
}

TEST_F(WiringDrawerTest, AnInputMayBeWiredToSeveralParams) {
    EXPECT_CALL(spread_ranks, spread_ranks(1, 50, 1)).WillOnce(Return(ranks_t{0}));
    EXPECT_EQ(sut.draw_wirings(3, 1, 50), (wirings_t{{0, 0, 0}}));
}

TEST_F(WiringDrawerTest, AFunctionOfNoParamsHasOneWiring) {
    EXPECT_CALL(spread_ranks, spread_ranks(1, 50, 3)).WillOnce(Return(ranks_t{0}));
    EXPECT_EQ(sut.draw_wirings(0, 3, 50), (wirings_t{{}}));
}

TEST_F(WiringDrawerTest, AFunctionOfNoParamsAndNoInputsHasOneWiring) {
    EXPECT_CALL(spread_ranks, spread_ranks(1, 50, 0)).WillOnce(Return(ranks_t{0}));
    EXPECT_EQ(sut.draw_wirings(0, 0, 50), (wirings_t{{}}));
}

TEST_F(WiringDrawerTest, NoInputsForSomeParamsMeansNoWiringAndNoRanksSpread) {
    EXPECT_CALL(spread_ranks, spread_ranks(_, _, _)).Times(0);
    EXPECT_EQ(sut.draw_wirings(2, 0, 50), wirings_t{});
}

TEST_F(WiringDrawerTest, AMostOfZeroMeansNoWiringAndNoRanksSpread) {
    EXPECT_CALL(spread_ranks, spread_ranks(_, _, _)).Times(0);
    EXPECT_EQ(sut.draw_wirings(1, 3, 0), wirings_t{});
}

TEST_F(WiringDrawerTest, ACountThatWouldOverflowIsHeldPastAnyMost) {
    size_t wiring_count = 0;
    EXPECT_CALL(spread_ranks, spread_ranks(_, 3, 1000))
        .WillOnce([&wiring_count](size_t rank_count, size_t, size_t) {
            wiring_count = rank_count;
            return ranks_t{0, 1, 2};
        });
    const wirings_t drawn = sut.draw_wirings(64, 1000, 3);
    EXPECT_GT(wiring_count, size_t{1} << 50);
    ASSERT_EQ(drawn.size(), 3u);
    for (const std::vector<size_t>& wiring : drawn) EXPECT_EQ(wiring.size(), 64u);
}
