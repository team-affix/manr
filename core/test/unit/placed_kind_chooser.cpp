#include <memory>
#include <optional>
#include <stdexcept>
#include <vector>
#include <gmock/gmock.h>
#include <gtest/gtest.h>
#include "infrastructure/placed_kind_chooser.hpp"

namespace {

using ::testing::_;
using ::testing::NiceMock;
using ::testing::Return;

using odds_t = std::vector<size_t>;

struct MockGetGrowingPermille {
    MOCK_METHOD(size_t, get_growing_permille, (), (const));
};
struct MockChooseOdds {
    MOCK_METHOD(size_t, choose_odds, (const odds_t&));
};

using chooser_t = placed_kind_chooser<NiceMock<MockGetGrowingPermille>, NiceMock<MockChooseOdds>>;

// Laws take 200 thousandths, helpers 300 (reused with odds 400 in 1000), merges 100, cut replacement the rest, 400;
// laws grow with odds 250 in 1000. By default every kind can be made: a nongrowing and a growing rewrite, a merge and
// a helper to reuse, at a place that calls no helper.
struct PlacedKindChooserTest : public ::testing::Test {
    NiceMock<MockGetGrowingPermille> get_growing_permille;
    NiceMock<MockChooseOdds> choose_odds;
    chooser_t sut{get_growing_permille, choose_odds, 200, 300, 100, 400};

    expression model{.parameter_count = 1, .roots = {}, .nodes = {}};
    dag_rewrite rewrite{.traced = traced_cut{.cut = cut{.expression = &model, .root = 2, .frontier = {}},
                                             .region = cut_region{.interior = {2}, .edges = {},
                                                                  .reads_arguments = true},
                                             .signature = function_signature{.parameter_count = 1},
                                             .rows = {}},
                        .usages = {},
                        .definition = nullptr};
    placed_moves moves{.rewrites = dag_rewrites{.nongrowing = {rewrite}, .growing = {rewrite}},
                       .inlinable = false,
                       .merges = {dag_merge{.partner = 1, .usages = {}}},
                       .evaluations = {},
                       .reusable = true};

    void SetUp() override {
        ON_CALL(get_growing_permille, get_growing_permille()).WillByDefault(Return(250));
    }
};

}

TEST_F(PlacedKindChooserTest, EveryKindThatCanBeMadeIsOfferedWithItsOdds) {
    EXPECT_CALL(choose_odds, choose_odds(odds_t{150000, 50000, 100000, 120000, 180000, 400000})).WillOnce(Return(5));
    sut.choose_kind(moves);
}

TEST_F(PlacedKindChooserTest, AKindThatCannotBeMadeHasNoOdds) {
    moves.rewrites = dag_rewrites{.nongrowing = {}, .growing = {}};
    moves.merges.clear();
    moves.reusable = false;
    EXPECT_CALL(choose_odds, choose_odds(odds_t{0, 0, 0, 0, 180000, 400000})).WillOnce(Return(5));
    sut.choose_kind(moves);
}

TEST_F(PlacedKindChooserTest, APlaceCallingAHelperCanGrowWithNoGrowingRewrite) {
    moves.rewrites.growing.clear();
    moves.inlinable = true;
    EXPECT_CALL(choose_odds, choose_odds(odds_t{150000, 50000, 100000, 120000, 180000, 400000})).WillOnce(Return(1));
    sut.choose_kind(moves);
}

TEST_F(PlacedKindChooserTest, TheGrowingOddsAreCappedAtAThousand) {
    ON_CALL(get_growing_permille, get_growing_permille()).WillByDefault(Return(4000));
    EXPECT_CALL(choose_odds, choose_odds(odds_t{0, 200000, 100000, 120000, 180000, 400000})).WillOnce(Return(5));
    sut.choose_kind(moves);
}

TEST_F(PlacedKindChooserTest, TheKindIsTheOneChosenInTheOrderOffered) {
    EXPECT_CALL(choose_odds, choose_odds(_))
        .WillOnce(Return(0))
        .WillOnce(Return(1))
        .WillOnce(Return(2))
        .WillOnce(Return(3))
        .WillOnce(Return(4))
        .WillOnce(Return(5));
    EXPECT_EQ(sut.choose_kind(moves), move_kind::nongrowing_law);
    EXPECT_EQ(sut.choose_kind(moves), move_kind::growing_law);
    EXPECT_EQ(sut.choose_kind(moves), move_kind::merge);
    EXPECT_EQ(sut.choose_kind(moves), move_kind::reuse);
    EXPECT_EQ(sut.choose_kind(moves), move_kind::create);
    EXPECT_EQ(sut.choose_kind(moves), move_kind::synthesis);
}

#ifdef DEBUG
TEST_F(PlacedKindChooserTest, OddsOfTheOtherKindsPastAThousandAreRejected) {
    chooser_t over{get_growing_permille, choose_odds, 500, 400, 200, 400};
    EXPECT_THROW(over.choose_kind(moves), std::logic_error);
}

TEST_F(PlacedKindChooserTest, ReuseOddsPastAThousandAreRejected) {
    chooser_t over{get_growing_permille, choose_odds, 200, 300, 100, 1001};
    EXPECT_THROW(over.choose_kind(moves), std::logic_error);
}
#endif
