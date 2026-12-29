#include <memory>
#include <optional>
#include <string>
#include <utility>
#include <vector>
#include <gmock/gmock.h>
#include <gtest/gtest.h>
#include "infrastructure/placed_move_maker.hpp"

namespace {

using ::testing::_;
using ::testing::NiceMock;
using ::testing::Ref;
using ::testing::Return;

using odds_t = std::vector<size_t>;

struct MockTryWriteCandidate {
    MOCK_METHOD(bool, try_write_candidate,
                (const traced_cut&, const std::vector<dag_usage>&, std::shared_ptr<const function_definition>));
};
struct MockTryInlineCall {
    MOCK_METHOD(bool, try_inline_call, (expression&, node_id));
};
struct MockMergeNodes {
    MOCK_METHOD(void, merge_nodes,
                (expression&, const std::vector<dag_usage>&, node_id,
                 (const std::vector<std::pair<evaluation*, record*>>&)));
};
struct MockPerturbHelperSynthesis {
    MOCK_METHOD(bool, perturb_synthesis, (expression&));
};
struct MockTryCreateHelper {
    MOCK_METHOD(bool, try_create_helper, (expression&));
};
struct MockPerturbSynthesis {
    MOCK_METHOD(bool, perturb_synthesis, (expression&));
};
struct MockChooseOdds {
    MOCK_METHOD(size_t, choose_odds, (const odds_t&));
};

// The place is node 2 of `placed`, an expression the model reaches. Two nongrowing rewrites and one growing rewrite
// can be written there, it calls no helper, and it has two merges, into 1 and into 3. Its expression is evaluated once.
struct PlacedMoveMakerTest : public ::testing::Test {
    NiceMock<MockTryWriteCandidate> try_write_candidate;
    NiceMock<MockTryInlineCall> try_inline_call;
    NiceMock<MockMergeNodes> merge_nodes;
    NiceMock<MockPerturbHelperSynthesis> perturb_helper_synthesis;
    NiceMock<MockTryCreateHelper> try_create_helper;
    NiceMock<MockPerturbSynthesis> perturb_synthesis;
    NiceMock<MockChooseOdds> choose_odds;
    placed_move_maker<NiceMock<MockTryWriteCandidate>, NiceMock<MockTryInlineCall>, NiceMock<MockMergeNodes>,
                      NiceMock<MockPerturbHelperSynthesis>, NiceMock<MockTryCreateHelper>,
                      NiceMock<MockPerturbSynthesis>, NiceMock<MockChooseOdds>>
        sut{try_write_candidate, try_inline_call,   merge_nodes, perturb_helper_synthesis,
            try_create_helper,   perturb_synthesis, choose_odds};

    expression model{.parameter_count = 1, .roots = {}, .nodes = {}};
    expression placed{.parameter_count = 1, .roots = {}, .nodes = {}};
    evaluation evaluated{.expression = nullptr, .arguments = {}, .records = {}, .owners = {}};
    record root{.outputs = {}, .steps = 0, .evaluations = {}};
    std::vector<std::pair<evaluation*, record*>> listed{{&evaluated, &root}};
    std::shared_ptr<const function_definition> first = make_definition("first");
    std::shared_ptr<const function_definition> second = make_definition("second");
    std::shared_ptr<const function_definition> grown = make_definition("grown");
    dag_usage under_root{.parent = std::nullopt, .slot = 0};
    dag_usage under_four{.parent = 4, .slot = 1};
    placed_moves moves{.rewrites = dag_rewrites{.nongrowing = {make_rewrite(first), make_rewrite(second)},
                                                .growing = {make_rewrite(grown)}},
                       .inlinable = false,
                       .merges = {dag_merge{.partner = 1, .usages = {under_root}},
                                  dag_merge{.partner = 3, .usages = {under_four}}},
                       .evaluations = listed,
                       .reusable = true};

    static std::shared_ptr<const function_definition> make_definition(std::string name) {
        return std::make_shared<const function_definition>(
            function_definition{.name = name, .parameter_count = 1, .callable = {}, .expression = nullptr});
    }

    dag_rewrite make_rewrite(std::shared_ptr<const function_definition> definition) {
        return dag_rewrite{.traced = traced_cut{.cut = cut{.expression = &placed, .root = 2, .frontier = {}},
                                                .region = cut_region{.interior = {2}, .edges = {},
                                                                     .reads_arguments = true},
                                                .signature = function_signature{.parameter_count = 1},
                                                .rows = {}},
                           .usages = {under_root},
                           .definition = definition};
    }
};

}

TEST_F(PlacedMoveMakerTest, ANongrowingLawWritesTheChosenRewriteEveryOneAsLikely) {
    EXPECT_CALL(choose_odds, choose_odds(odds_t{1, 1})).WillOnce(Return(1));
    EXPECT_CALL(try_write_candidate, try_write_candidate(_, std::vector<dag_usage>{under_root}, second))
        .WillOnce(Return(true));
    EXPECT_TRUE(sut.make_move(move_kind::nongrowing_law, moves, model, placed, 2));
}

TEST_F(PlacedMoveMakerTest, ANongrowingLawNeverInlinesEvenWhenThePlaceCallsAHelper) {
    moves.inlinable = true;
    EXPECT_CALL(choose_odds, choose_odds(odds_t{1, 1})).WillOnce(Return(0));
    EXPECT_CALL(try_inline_call, try_inline_call(_, _)).Times(0);
    EXPECT_CALL(try_write_candidate, try_write_candidate(_, _, first)).WillOnce(Return(true));
    sut.make_move(move_kind::nongrowing_law, moves, model, placed, 2);
}

TEST_F(PlacedMoveMakerTest, AGrowingLawAtAPlaceCallingNoHelperOffersOnlyItsRewrites) {
    EXPECT_CALL(choose_odds, choose_odds(odds_t{1})).WillOnce(Return(0));
    EXPECT_CALL(try_inline_call, try_inline_call(_, _)).Times(0);
    EXPECT_CALL(try_write_candidate, try_write_candidate(_, _, grown)).WillOnce(Return(true));
    EXPECT_TRUE(sut.make_move(move_kind::growing_law, moves, model, placed, 2));
}

TEST_F(PlacedMoveMakerTest, AGrowingLawOffersInliningPastItsRewritesWhenThePlaceCallsAHelper) {
    moves.inlinable = true;
    EXPECT_CALL(choose_odds, choose_odds(odds_t{1, 1})).WillOnce(Return(0));
    EXPECT_CALL(try_write_candidate, try_write_candidate(_, _, grown)).WillOnce(Return(false));
    EXPECT_FALSE(sut.make_move(move_kind::growing_law, moves, model, placed, 2));
}

TEST_F(PlacedMoveMakerTest, AGrowingLawChosenPastItsRewritesInlinesThePlacesCall) {
    moves.inlinable = true;
    EXPECT_CALL(choose_odds, choose_odds(odds_t{1, 1})).WillOnce(Return(1));
    EXPECT_CALL(try_write_candidate, try_write_candidate(_, _, _)).Times(0);
    EXPECT_CALL(try_inline_call, try_inline_call(Ref(placed), 2)).WillOnce(Return(true));
    EXPECT_TRUE(sut.make_move(move_kind::growing_law, moves, model, placed, 2));
}

TEST_F(PlacedMoveMakerTest, APlaceCallingAHelperGrowsByInliningItWithNoGrowingRewrite) {
    moves.rewrites.growing.clear();
    moves.inlinable = true;
    EXPECT_CALL(choose_odds, choose_odds(odds_t{1})).WillOnce(Return(0));
    EXPECT_CALL(try_inline_call, try_inline_call(Ref(placed), 2)).WillOnce(Return(true));
    EXPECT_TRUE(sut.make_move(move_kind::growing_law, moves, model, placed, 2));
}

TEST_F(PlacedMoveMakerTest, AMergeIsChosenAmongThePlacesMergesAndAlwaysMade) {
    EXPECT_CALL(choose_odds, choose_odds(odds_t{1, 1})).WillOnce(Return(1));
    EXPECT_CALL(merge_nodes, merge_nodes(Ref(placed), std::vector<dag_usage>{under_four}, 3, listed));
    EXPECT_TRUE(sut.make_move(move_kind::merge, moves, model, placed, 2));
}

TEST_F(PlacedMoveMakerTest, ReuseCreationAndCutReplacementAreHandedTheModelAndChooseNothingHere) {
    EXPECT_CALL(choose_odds, choose_odds(_)).Times(0);
    EXPECT_CALL(perturb_helper_synthesis, perturb_synthesis(Ref(model))).WillOnce(Return(true));
    EXPECT_CALL(try_create_helper, try_create_helper(Ref(model))).WillOnce(Return(false));
    EXPECT_CALL(perturb_synthesis, perturb_synthesis(Ref(model))).WillOnce(Return(true));
    EXPECT_TRUE(sut.make_move(move_kind::reuse, moves, model, placed, 2));
    EXPECT_FALSE(sut.make_move(move_kind::create, moves, model, placed, 2));
    EXPECT_TRUE(sut.make_move(move_kind::synthesis, moves, model, placed, 2));
}
