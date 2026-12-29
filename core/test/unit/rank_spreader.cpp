#include <cstddef>
#include <set>
#include <vector>
#include <gtest/gtest.h>
#include "infrastructure/rank_spreader.hpp"

namespace {

using ranks_t = std::vector<size_t>;

struct RankSpreaderTest : public ::testing::Test {
    rank_spreader sut;
};

}

TEST_F(RankSpreaderTest, EveryRankIsGivenInOrderWhenTheyFitUnderTheMost) {
    EXPECT_EQ(sut.spread_ranks(4, 6, 2), (ranks_t{0, 1, 2, 3}));
}

TEST_F(RankSpreaderTest, EveryRankIsGivenWhenThereAreExactlyTheMost) {
    EXPECT_EQ(sut.spread_ranks(4, 4, 2), (ranks_t{0, 1, 2, 3}));
}

TEST_F(RankSpreaderTest, NoRanksMeansNone) {
    EXPECT_EQ(sut.spread_ranks(0, 6, 3), ranks_t{});
}

TEST_F(RankSpreaderTest, AMostOfZeroMeansNone) {
    EXPECT_EQ(sut.spread_ranks(9, 0, 3), ranks_t{});
}

TEST_F(RankSpreaderTest, PastTheMostTheRanksAreAStrideApartFromZero) {
    // Nine ranks, two asked for: the stride 4 shares no factor with 3.
    EXPECT_EQ(sut.spread_ranks(9, 2, 3), (ranks_t{0, 4}));
}

TEST_F(RankSpreaderTest, AStrideSharingAFactorWithTheFirstRadixIsMadeSmaller) {
    // Sixteen ranks, four asked for: the stride 4 shares 2 with 4, so it is 3.
    EXPECT_EQ(sut.spread_ranks(16, 4, 4), (ranks_t{0, 3, 6, 9}));
    // 24 ranks, six asked for: the stride 4 shares 2 with 4, so it is 3.
    EXPECT_EQ(sut.spread_ranks(24, 6, 4), (ranks_t{0, 3, 6, 9, 12, 15}));
}

TEST_F(RankSpreaderTest, AMostOfOnePastItGivesOnlyTheFirstRank) {
    EXPECT_EQ(sut.spread_ranks(6, 1, 3), (ranks_t{0}));
}

TEST_F(RankSpreaderTest, AFirstRadixOfZeroOrOneLeavesTheStrideAsItIs) {
    EXPECT_EQ(sut.spread_ranks(8, 2, 1), (ranks_t{0, 4}));
    EXPECT_EQ(sut.spread_ranks(1, 5, 0), (ranks_t{0}));
}

TEST_F(RankSpreaderTest, ExactlyTheMostDistinctRanksBelowTheCountAreGivenEvenWhenFarMoreExist) {
    const size_t rank_count = size_t{1} << 62;
    const ranks_t spread = sut.spread_ranks(rank_count, 50, 20);
    EXPECT_EQ(spread.size(), 50u);
    EXPECT_EQ(std::set<size_t>(spread.begin(), spread.end()).size(), 50u);
    for (const size_t rank : spread) EXPECT_LT(rank, rank_count);
}

TEST_F(RankSpreaderTest, TheSameArgumentsGiveTheSameRanks) {
    EXPECT_EQ(sut.spread_ranks(1000, 30, 7), sut.spread_ranks(1000, 30, 7));
}
