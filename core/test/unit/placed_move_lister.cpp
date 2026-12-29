#include <memory>
#include <optional>
#include <utility>
#include <vector>
#include <gmock/gmock.h>
#include <gtest/gtest.h>
#include "infrastructure/placed_move_lister.hpp"

namespace {

using ::testing::_;
using ::testing::NiceMock;
using ::testing::Ref;
using ::testing::Return;
using ::testing::ReturnRef;

using helpers_t = std::vector<std::shared_ptr<const function_definition>>;
using listed_t = std::vector<std::pair<evaluation*, record*>>;

struct MockListRewrites {
    MOCK_METHOD(dag_rewrites, list_rewrites, (expression&, node_id));
};
struct MockFindHelperCall {
    MOCK_METHOD(const node::call*, find_helper_call, (const expression&, node_id), (const));
};
struct MockListEvaluations {
    MOCK_METHOD(listed_t, list_evaluations, (const expression*), (const));
};
struct MockPickEvaluations {
    MOCK_METHOD(std::vector<evaluation*>, pick_evaluations, (const listed_t&), (const));
};
struct MockListMerges {
    MOCK_METHOD(std::vector<dag_merge>, list_merges, (const expression&, node_id, const std::vector<evaluation*>&));
};
struct MockGetHelpers {
    MOCK_METHOD(const helpers_t&, get_helpers, (), (const));
};

// The place is node 2 of the model, a call of `not`. By default one nongrowing rewrite and no growing one can be
// written there, it calls no helper, it has one merge (into 1), and the model, evaluated once, has a helper.
struct PlacedMoveListerTest : public ::testing::Test {
    NiceMock<MockListRewrites> list_rewrites;
    NiceMock<MockFindHelperCall> find_helper_call;
    NiceMock<MockListEvaluations> list_evaluations;
    NiceMock<MockPickEvaluations> pick_evaluations;
    NiceMock<MockListMerges> list_merges;
    NiceMock<MockGetHelpers> get_helpers;
    placed_move_lister<NiceMock<MockListRewrites>, NiceMock<MockFindHelperCall>, NiceMock<MockListEvaluations>,
                       NiceMock<MockPickEvaluations>, NiceMock<MockListMerges>, NiceMock<MockGetHelpers>>
        sut{list_rewrites, find_helper_call, list_evaluations, pick_evaluations, list_merges, get_helpers};

    std::shared_ptr<const function_definition> not_definition = std::make_shared<const function_definition>(
        function_definition{.name = "not", .parameter_count = 1, .callable = {}, .expression = nullptr});
    expression model{.parameter_count = 1,
                     .roots = {2},
                     .nodes = {{1, node{.content = node::param{.index = 0}}},
                               {2, node{.content = node::call{.definition = not_definition, .children = {1}}}}}};
    evaluation evaluated{.expression = nullptr, .arguments = {}, .records = {}, .owners = {}};
    record root{.outputs = {}, .steps = 0, .evaluations = {}};
    listed_t listed{{&evaluated, &root}};
    std::vector<evaluation*> picked{&evaluated};
    helpers_t helpers{not_definition};
    helpers_t no_helpers{};
    dag_rewrite rewrite{.traced = traced_cut{.cut = cut{.expression = &model, .root = 2, .frontier = {}},
                                             .region = cut_region{.interior = {2}, .edges = {},
                                                                  .reads_arguments = true},
                                             .signature = function_signature{.parameter_count = 1},
                                             .rows = {}},
                        .usages = {dag_usage{.parent = std::nullopt, .slot = 0}},
                        .definition = not_definition};
    std::vector<dag_merge> merges{dag_merge{.partner = 1, .usages = {dag_usage{.parent = std::nullopt, .slot = 0}}}};

    void SetUp() override {
        ON_CALL(list_rewrites, list_rewrites(_, _)).WillByDefault([this](expression&, node_id) {
            return dag_rewrites{.nongrowing = {rewrite}, .growing = {}};
        });
        ON_CALL(find_helper_call, find_helper_call(_, _)).WillByDefault(Return(nullptr));
        ON_CALL(list_evaluations, list_evaluations(_)).WillByDefault(Return(listed));
        ON_CALL(pick_evaluations, pick_evaluations(_)).WillByDefault(Return(picked));
        ON_CALL(list_merges, list_merges(_, _, _)).WillByDefault(Return(merges));
        ON_CALL(get_helpers, get_helpers()).WillByDefault(ReturnRef(helpers));
    }
};

}

TEST_F(PlacedMoveListerTest, TheRewritesListedAtThePlaceAreGiven) {
    EXPECT_CALL(list_rewrites, list_rewrites(Ref(model), 2));
    const placed_moves moves = sut.list_moves(model, 2);
    ASSERT_EQ(moves.rewrites.nongrowing.size(), 1u);
    EXPECT_EQ(moves.rewrites.nongrowing[0].definition, not_definition);
    EXPECT_TRUE(moves.rewrites.growing.empty());
}

TEST_F(PlacedMoveListerTest, APlaceCallingNoHelperIsNotInlinable) {
    EXPECT_CALL(find_helper_call, find_helper_call(Ref(model), 2)).WillOnce(Return(nullptr));
    EXPECT_FALSE(sut.list_moves(model, 2).inlinable);
}

TEST_F(PlacedMoveListerTest, APlaceCallingAHelperIsInlinable) {
    const node::call& call = std::get<node::call>(model.nodes.at(2).content);
    ON_CALL(find_helper_call, find_helper_call(_, _)).WillByDefault(Return(&call));
    EXPECT_TRUE(sut.list_moves(model, 2).inlinable);
}

TEST_F(PlacedMoveListerTest, TheMergesAreListedOverTheEvaluationsPickedFromThoseOfThePlacesExpression) {
    EXPECT_CALL(list_evaluations, list_evaluations(&model));
    EXPECT_CALL(pick_evaluations, pick_evaluations(listed));
    EXPECT_CALL(list_merges, list_merges(Ref(model), 2, picked));
    EXPECT_EQ(sut.list_moves(model, 2).merges, merges);
}

TEST_F(PlacedMoveListerTest, TheEvaluationsAreGivenWithTheirRecords) {
    EXPECT_EQ(sut.list_moves(model, 2).evaluations, listed);
}

TEST_F(PlacedMoveListerTest, AModelWithAHelperIsReusable) {
    EXPECT_TRUE(sut.list_moves(model, 2).reusable);
}

TEST_F(PlacedMoveListerTest, AModelWithNoHelperIsNotReusable) {
    ON_CALL(get_helpers, get_helpers()).WillByDefault(ReturnRef(no_helpers));
    EXPECT_FALSE(sut.list_moves(model, 2).reusable);
}
