#include <optional>
#include <utility>
#include <vector>
#include <gmock/gmock.h>
#include <gtest/gtest.h>
#include "infrastructure/placed_model_perturber.hpp"

namespace {

using ::testing::_;
using ::testing::InSequence;
using ::testing::NiceMock;
using ::testing::Ref;
using ::testing::Return;

using place_t = std::optional<std::pair<expression*, node_id>>;

struct MockChooseRoot {
    MOCK_METHOD(place_t, choose_root, ());
};
struct MockSetPlace {
    MOCK_METHOD(void, set_place, (expression*, node_id));
};
struct MockListMoves {
    MOCK_METHOD(placed_moves, list_moves, (expression&, node_id));
};
struct MockChooseKind {
    MOCK_METHOD(move_kind, choose_kind, (const placed_moves&));
};
struct MockMakeMove {
    MOCK_METHOD(bool, make_move, (move_kind, placed_moves&, expression&, expression&, node_id));
};

// The place chosen is node 2 of `placed`, an expression the model reaches. One merge, into 1, can be made there, and
// the kind chosen is a merge.
struct PlacedModelPerturberTest : public ::testing::Test {
    NiceMock<MockChooseRoot> choose_root;
    NiceMock<MockSetPlace> set_place;
    NiceMock<MockListMoves> list_moves;
    NiceMock<MockChooseKind> choose_kind;
    NiceMock<MockMakeMove> make_move;
    placed_model_perturber<NiceMock<MockChooseRoot>, NiceMock<MockSetPlace>, NiceMock<MockListMoves>,
                           NiceMock<MockChooseKind>, NiceMock<MockMakeMove>>
        sut{choose_root, set_place, list_moves, choose_kind, make_move};

    expression model{.parameter_count = 1, .roots = {}, .nodes = {}};
    expression placed{.parameter_count = 1, .roots = {}, .nodes = {}};
    std::vector<dag_merge> merges{dag_merge{.partner = 1, .usages = {}}};

    void SetUp() override {
        ON_CALL(choose_root, choose_root()).WillByDefault(Return(place_t({&placed, 2})));
        ON_CALL(list_moves, list_moves(_, _)).WillByDefault([this](expression&, node_id) {
            return placed_moves{.rewrites = dag_rewrites{.nongrowing = {}, .growing = {}},
                                .inlinable = false,
                                .merges = merges,
                                .evaluations = {},
                                .reusable = false};
        });
        ON_CALL(choose_kind, choose_kind(_)).WillByDefault(Return(move_kind::merge));
        ON_CALL(make_move, make_move(_, _, _, _, _)).WillByDefault(Return(true));
    }
};

}

TEST_F(PlacedModelPerturberTest, NoPlaceChangesNothingAndListsChoosesAndMakesNothing) {
    ON_CALL(choose_root, choose_root()).WillByDefault(Return(place_t()));
    EXPECT_CALL(set_place, set_place(_, _)).Times(0);
    EXPECT_CALL(list_moves, list_moves(_, _)).Times(0);
    EXPECT_CALL(choose_kind, choose_kind(_)).Times(0);
    EXPECT_CALL(make_move, make_move(_, _, _, _, _)).Times(0);
    EXPECT_FALSE(sut.perturb_model(model));
}

TEST_F(PlacedModelPerturberTest, ThePlaceIsKeptThenItsMovesListedThenAKindChosenThenTheMoveMade) {
    InSequence order;
    EXPECT_CALL(choose_root, choose_root());
    EXPECT_CALL(set_place, set_place(&placed, 2));
    EXPECT_CALL(list_moves, list_moves(Ref(placed), 2));
    EXPECT_CALL(choose_kind, choose_kind(_));
    EXPECT_CALL(make_move, make_move(_, _, _, _, _));
    sut.perturb_model(model);
}

TEST_F(PlacedModelPerturberTest, TheKindIsChosenAmongTheMovesListed) {
    EXPECT_CALL(choose_kind, choose_kind(_)).WillOnce([this](const placed_moves& moves) {
        EXPECT_EQ(moves.merges, merges);
        return move_kind::merge;
    });
    sut.perturb_model(model);
}

TEST_F(PlacedModelPerturberTest, TheMoveOfTheKindChosenIsMadeOutOfTheMovesListedAtThePlaceWithTheModel) {
    ON_CALL(choose_kind, choose_kind(_)).WillByDefault(Return(move_kind::create));
    EXPECT_CALL(make_move, make_move(move_kind::create, _, Ref(model), Ref(placed), 2))
        .WillOnce([this](move_kind, placed_moves& moves, expression&, expression&, node_id) {
            EXPECT_EQ(moves.merges, merges);
            return true;
        });
    sut.perturb_model(model);
}

TEST_F(PlacedModelPerturberTest, WhetherTheModelChangedIsWhatTheMoveSays) {
    EXPECT_CALL(make_move, make_move(_, _, _, _, _)).WillOnce(Return(true)).WillOnce(Return(false));
    EXPECT_TRUE(sut.perturb_model(model));
    EXPECT_FALSE(sut.perturb_model(model));
}
