#include <memory>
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
using ::testing::ReturnRef;

using odds_t = std::vector<size_t>;
using place_t = std::optional<std::pair<expression*, node_id>>;
using helpers_t = std::vector<std::shared_ptr<const function_definition>>;

struct MockChooseRoot {
    MOCK_METHOD(place_t, choose_root, ());
};
struct MockSetPlace {
    MOCK_METHOD(void, set_place, (expression*, node_id));
};
struct MockListRewrites {
    MOCK_METHOD(dag_rewrites, list_rewrites, (expression&, node_id));
};
struct MockGetGrowingPermille {
    MOCK_METHOD(size_t, get_growing_permille, (), (const));
};
struct MockTryWriteCandidate {
    MOCK_METHOD(bool, try_write_candidate,
                (const traced_cut&, const std::vector<dag_usage>&, std::shared_ptr<const function_definition>));
};
struct MockTryInlineCall {
    MOCK_METHOD(bool, try_inline_call, (expression&, node_id));
};
struct MockListEvaluations {
    MOCK_METHOD((std::vector<std::pair<evaluation*, record*>>), list_evaluations, (const expression*), (const));
};
struct MockListMerges {
    MOCK_METHOD(std::vector<dag_merge>, list_merges, (const expression&, node_id, const std::vector<evaluation*>&));
};
struct MockMergeNodes {
    MOCK_METHOD(void, merge_nodes,
                (expression&, const std::vector<dag_usage>&, node_id,
                 (const std::vector<std::pair<evaluation*, record*>>&)));
};
struct MockGetHelpers {
    MOCK_METHOD(const helpers_t&, get_helpers, (), (const));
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

// Laws take 200 thousandths, helpers 300 (reused with odds 400 in 1000), merges 100, cut replacement the rest, 400;
// laws grow with odds 250 in 1000. The place is node 2 of the model, a call of `not`; node 3 calls the helper `h`.
// By default, two nongrowing rewrites and one growing rewrite can be written at the place, which has one merge (into
// 1), and there is a helper. The model is evaluated once.
struct PlacedModelPerturberTest : public ::testing::Test {
    NiceMock<MockChooseRoot> choose_root;
    NiceMock<MockSetPlace> set_place;
    NiceMock<MockListRewrites> list_rewrites;
    NiceMock<MockGetGrowingPermille> get_growing_permille;
    NiceMock<MockTryWriteCandidate> try_write_candidate;
    NiceMock<MockTryInlineCall> try_inline_call;
    NiceMock<MockListEvaluations> list_evaluations;
    NiceMock<MockListMerges> list_merges;
    NiceMock<MockMergeNodes> merge_nodes;
    NiceMock<MockGetHelpers> get_helpers;
    NiceMock<MockPerturbHelperSynthesis> perturb_helper_synthesis;
    NiceMock<MockTryCreateHelper> try_create_helper;
    NiceMock<MockPerturbSynthesis> perturb_synthesis;
    NiceMock<MockChooseOdds> choose_odds;
    placed_model_perturber<NiceMock<MockChooseRoot>, NiceMock<MockSetPlace>, NiceMock<MockListRewrites>,
                           NiceMock<MockGetGrowingPermille>, NiceMock<MockTryWriteCandidate>,
                           NiceMock<MockTryInlineCall>, NiceMock<MockListEvaluations>, NiceMock<MockListMerges>,
                           NiceMock<MockMergeNodes>, NiceMock<MockGetHelpers>, NiceMock<MockPerturbHelperSynthesis>,
                           NiceMock<MockTryCreateHelper>, NiceMock<MockPerturbSynthesis>, NiceMock<MockChooseOdds>>
        sut{choose_root,       set_place,        list_rewrites,  get_growing_permille,     try_write_candidate,
            try_inline_call,   list_evaluations, list_merges,    merge_nodes,              get_helpers,
            perturb_helper_synthesis, try_create_helper, perturb_synthesis, choose_odds, 200, 300, 100, 400};

    std::shared_ptr<const function_definition> not_definition = std::make_shared<const function_definition>(
        function_definition{.name = "not", .parameter_count = 1, .callable = {}, .expression = nullptr});
    std::shared_ptr<expression> helper_body =
        std::make_shared<expression>(expression{.parameter_count = 1, .roots = {}, .nodes = {}});
    std::shared_ptr<const function_definition> helper = std::make_shared<const function_definition>(
        function_definition{.name = "h", .parameter_count = 1, .callable = {}, .expression = helper_body});
    expression model{.parameter_count = 1,
                     .roots = {2},
                     .nodes = {{1, node{.content = node::param{.index = 0}}},
                               {2, node{.content = node::call{.definition = not_definition, .children = {1}}}},
                               {3, node{.content = node::call{.definition = helper, .children = {1}}}}}};
    evaluation evaluated{.expression = nullptr, .arguments = {}, .records = {}, .owners = {}};
    record root{.outputs = {}, .steps = 0, .evaluations = {}};
    std::vector<std::pair<evaluation*, record*>> listed{{&evaluated, &root}};
    helpers_t helpers{helper};
    helpers_t no_helpers{};
    std::shared_ptr<const function_definition> first = make_definition("first");
    std::shared_ptr<const function_definition> second = make_definition("second");
    std::shared_ptr<const function_definition> grown = make_definition("grown");
    dag_rewrites rewrites{.nongrowing = {make_rewrite(first), make_rewrite(second)}, .growing = {make_rewrite(grown)}};
    std::vector<dag_merge> merges{dag_merge{.partner = 1, .usages = {dag_usage{.parent = std::nullopt, .slot = 0}}}};

    static std::shared_ptr<const function_definition> make_definition(std::string name) {
        return std::make_shared<const function_definition>(
            function_definition{.name = name, .parameter_count = 1, .callable = {}, .expression = nullptr});
    }

    dag_rewrite make_rewrite(std::shared_ptr<const function_definition> definition) {
        return dag_rewrite{.traced = traced_cut{.cut = cut{.expression = &model, .root = 2, .frontier = {}},
                                                .region = cut_region{.interior = {2}, .edges = {},
                                                                     .reads_arguments = true},
                                                .signature = function_signature{.parameter_count = 1},
                                                .rows = {}},
                           .usages = {dag_usage{.parent = std::nullopt, .slot = 0}},
                           .definition = definition};
    }

    void SetUp() override {
        ON_CALL(choose_root, choose_root()).WillByDefault(Return(place_t({&model, 2})));
        ON_CALL(list_rewrites, list_rewrites(_, _)).WillByDefault([this](expression&, node_id) { return rewrites; });
        ON_CALL(get_growing_permille, get_growing_permille()).WillByDefault(Return(250));
        ON_CALL(list_evaluations, list_evaluations(_)).WillByDefault(Return(listed));
        ON_CALL(list_merges, list_merges(_, _, _)).WillByDefault([this](const expression&, node_id,
                                                                        const std::vector<evaluation*>&) {
            return merges;
        });
        ON_CALL(get_helpers, get_helpers()).WillByDefault(ReturnRef(helpers));
        ON_CALL(try_write_candidate, try_write_candidate(_, _, _)).WillByDefault(Return(true));
    }
};

}

TEST_F(PlacedModelPerturberTest, NoPlaceChangesNothingAndChoosesNothing) {
    ON_CALL(choose_root, choose_root()).WillByDefault(Return(place_t()));
    EXPECT_CALL(choose_odds, choose_odds(_)).Times(0);
    EXPECT_FALSE(sut.perturb_model(model));
}

TEST_F(PlacedModelPerturberTest, ThePlaceIsKeptBeforeAnyMoveIsMade) {
    InSequence order;
    EXPECT_CALL(set_place, set_place(&model, 2));
    EXPECT_CALL(choose_odds, choose_odds(_)).WillOnce(Return(5));
    sut.perturb_model(model);
}

TEST_F(PlacedModelPerturberTest, EveryKindValidAtThePlaceIsOfferedWithItsOdds) {
    EXPECT_CALL(list_rewrites, list_rewrites(Ref(model), 2));
    EXPECT_CALL(list_merges, list_merges(Ref(model), 2, std::vector<evaluation*>{&evaluated}));
    EXPECT_CALL(choose_odds, choose_odds(odds_t{150000, 50000, 100000, 120000, 180000, 400000})).WillOnce(Return(5));
    sut.perturb_model(model);
}

TEST_F(PlacedModelPerturberTest, AKindInvalidAtThePlaceHasNoOdds) {
    rewrites = dag_rewrites{.nongrowing = {}, .growing = {}};
    merges.clear();
    ON_CALL(get_helpers, get_helpers()).WillByDefault(ReturnRef(no_helpers));
    EXPECT_CALL(choose_odds, choose_odds(odds_t{0, 0, 0, 0, 180000, 400000})).WillOnce(Return(5));
    sut.perturb_model(model);
}

TEST_F(PlacedModelPerturberTest, APlaceCallingAHelperCanGrowByInliningItWithNoGrowingRewrite) {
    rewrites.growing.clear();
    ON_CALL(choose_root, choose_root()).WillByDefault(Return(place_t({&model, 3})));
    EXPECT_CALL(choose_odds, choose_odds(odds_t{150000, 50000, 100000, 120000, 180000, 400000})).WillOnce(Return(1));
    EXPECT_CALL(choose_odds, choose_odds(odds_t{1})).WillOnce(Return(0));
    EXPECT_CALL(try_inline_call, try_inline_call(Ref(model), 3)).WillOnce(Return(true));
    EXPECT_TRUE(sut.perturb_model(model));
}

TEST_F(PlacedModelPerturberTest, ANongrowingLawWritesTheChosenRewriteEveryOneAsLikely) {
    EXPECT_CALL(choose_odds, choose_odds(odds_t{150000, 50000, 100000, 120000, 180000, 400000})).WillOnce(Return(0));
    EXPECT_CALL(choose_odds, choose_odds(odds_t{1, 1})).WillOnce(Return(1));
    EXPECT_CALL(try_write_candidate, try_write_candidate(_, rewrites.nongrowing[1].usages, second))
        .WillOnce(Return(true));
    EXPECT_TRUE(sut.perturb_model(model));
}

TEST_F(PlacedModelPerturberTest, AGrowingLawOffersInliningPastItsRewritesWhenThePlaceCallsAHelper) {
    ON_CALL(choose_root, choose_root()).WillByDefault(Return(place_t({&model, 3})));
    EXPECT_CALL(choose_odds, choose_odds(odds_t{150000, 50000, 100000, 120000, 180000, 400000})).WillOnce(Return(1));
    EXPECT_CALL(choose_odds, choose_odds(odds_t{1, 1})).WillOnce(Return(0));
    EXPECT_CALL(try_write_candidate, try_write_candidate(_, _, grown)).WillOnce(Return(false));
    EXPECT_FALSE(sut.perturb_model(model));
}

TEST_F(PlacedModelPerturberTest, AGrowingLawAtAPlaceCallingNoHelperOffersOnlyItsRewrites) {
    EXPECT_CALL(choose_odds, choose_odds(odds_t{150000, 50000, 100000, 120000, 180000, 400000})).WillOnce(Return(1));
    EXPECT_CALL(choose_odds, choose_odds(odds_t{1})).WillOnce(Return(0));
    EXPECT_CALL(try_inline_call, try_inline_call(_, _)).Times(0);
    EXPECT_CALL(try_write_candidate, try_write_candidate(_, _, grown));
    sut.perturb_model(model);
}

TEST_F(PlacedModelPerturberTest, AMergeIsChosenAmongThePlacesMergesAndAlwaysMade) {
    merges.push_back(dag_merge{.partner = 3, .usages = {dag_usage{.parent = 4, .slot = 1}}});
    EXPECT_CALL(choose_odds, choose_odds(odds_t{150000, 50000, 100000, 120000, 180000, 400000})).WillOnce(Return(2));
    EXPECT_CALL(choose_odds, choose_odds(odds_t{1, 1})).WillOnce(Return(1));
    EXPECT_CALL(merge_nodes,
                merge_nodes(Ref(model), std::vector<dag_usage>{dag_usage{.parent = 4, .slot = 1}}, 3, listed));
    EXPECT_TRUE(sut.perturb_model(model));
}

TEST_F(PlacedModelPerturberTest, ReuseCreationAndCutReplacementAreHandedTheModel) {
    EXPECT_CALL(choose_odds, choose_odds(_)).WillOnce(Return(3)).WillOnce(Return(4)).WillOnce(Return(5));
    EXPECT_CALL(perturb_helper_synthesis, perturb_synthesis(Ref(model))).WillOnce(Return(true));
    EXPECT_CALL(try_create_helper, try_create_helper(Ref(model))).WillOnce(Return(false));
    EXPECT_CALL(perturb_synthesis, perturb_synthesis(Ref(model))).WillOnce(Return(true));
    EXPECT_TRUE(sut.perturb_model(model));
    EXPECT_FALSE(sut.perturb_model(model));
    EXPECT_TRUE(sut.perturb_model(model));
}

TEST_F(PlacedModelPerturberTest, TheGrowingOddsAreCappedAtAThousand) {
    ON_CALL(get_growing_permille, get_growing_permille()).WillByDefault(Return(4000));
    EXPECT_CALL(choose_odds, choose_odds(odds_t{0, 200000, 100000, 120000, 180000, 400000})).WillOnce(Return(5));
    sut.perturb_model(model);
}
