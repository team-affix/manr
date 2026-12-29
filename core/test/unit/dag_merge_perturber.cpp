#include <memory>
#include <set>
#include <unordered_map>
#include <unordered_set>
#include <utility>
#include <vector>
#include <gmock/gmock.h>
#include <gtest/gtest.h>
#include "infrastructure/dag_merge_perturber.hpp"

namespace {

using ::testing::_;
using ::testing::InSequence;
using ::testing::NiceMock;
using ::testing::Ref;
using ::testing::Return;

struct MockGetNodeCount {
    MOCK_METHOD(size_t, get_node_count, (), (const));
};
struct MockGetNode {
    MOCK_METHOD((std::pair<expression*, node_id>), get_node, (size_t), (const));
};
struct MockListEvaluations {
    MOCK_METHOD((std::vector<std::pair<evaluation*, record*>>), list_evaluations, (const expression*), (const));
};
struct MockPickEvaluations {
    MOCK_METHOD(std::vector<evaluation*>, pick_evaluations,
                ((const std::vector<std::pair<evaluation*, record*>>&)), (const));
};
struct MockListMerges {
    MOCK_METHOD(std::vector<dag_merge>, list_merges, (const expression&, node_id, const std::vector<evaluation*>&));
};
struct MockPlanCascade {
    MOCK_METHOD(void, plan_cascade, (const expression&, node_id, dag_simulation&, dag_write_plan&), (const));
};
struct MockAcceptMove {
    MOCK_METHOD(bool, accept_move, (long long));
};
struct MockMergeNodes {
    MOCK_METHOD(void, merge_nodes,
                (expression&, const std::vector<dag_usage>&, node_id,
                 (const std::vector<std::pair<evaluation*, record*>>&)));
};
struct MockChoose {
    MOCK_METHOD(size_t, choose, (const choice_options&));
};

// Ten nodes are listed; the choice of 4 gives node 5 of the model, whose merges go to 3 (taking both usages) and to 8
// (taking one). The model is evaluated once. Choices are 0 unless a test says otherwise, so the chosen node is the one
// at 0, which is 5 too, and its first merge, into 3, is chosen. The cascade frees 5 and 6, and the move is accepted.
struct DagMergePerturberTest : public ::testing::Test {
    NiceMock<MockGetNodeCount> get_node_count;
    NiceMock<MockGetNode> get_node;
    NiceMock<MockListEvaluations> list_evaluations;
    NiceMock<MockPickEvaluations> pick_evaluations;
    NiceMock<MockListMerges> list_merges;
    NiceMock<MockPlanCascade> plan_cascade;
    NiceMock<MockAcceptMove> accept_move;
    NiceMock<MockMergeNodes> merge_nodes;
    NiceMock<MockChoose> choose;
    dag_merge_perturber<NiceMock<MockGetNodeCount>, NiceMock<MockGetNode>, NiceMock<MockListEvaluations>,
                        NiceMock<MockPickEvaluations>, NiceMock<MockListMerges>, NiceMock<MockPlanCascade>,
                        NiceMock<MockAcceptMove>, NiceMock<MockMergeNodes>, NiceMock<MockChoose>>
        sut{get_node_count, get_node,    list_evaluations, pick_evaluations, list_merges,
            plan_cascade,   accept_move, merge_nodes,      choose};
    expression model{.parameter_count = 1, .roots = {9}, .nodes = {}};
    evaluation evaluated{.expression = nullptr, .arguments = {}, .records = {}, .owners = {}};
    record root{.outputs = {}, .steps = 0, .evaluations = {}};
    std::vector<std::pair<evaluation*, record*>> listed{{&evaluated, &root}};
    dag_usage under_nine{.parent = 9, .slot = 0};
    dag_usage under_four{.parent = 4, .slot = 1};
    std::vector<dag_merge> merges{dag_merge{.partner = 3, .usages = {under_four, under_nine}},
                                  dag_merge{.partner = 8, .usages = {under_nine}}};

    void SetUp() override {
        ON_CALL(get_node_count, get_node_count()).WillByDefault(Return(10));
        ON_CALL(get_node, get_node(_)).WillByDefault(Return(std::make_pair(&model, node_id{5})));
        ON_CALL(list_evaluations, list_evaluations(_)).WillByDefault(Return(listed));
        ON_CALL(pick_evaluations, pick_evaluations(_)).WillByDefault(Return(std::vector<evaluation*>{&evaluated}));
        ON_CALL(list_merges, list_merges(_, _, _)).WillByDefault(Return(merges));
        ON_CALL(plan_cascade, plan_cascade(_, _, _, _))
            .WillByDefault([](const expression&, node_id, dag_simulation&, dag_write_plan& planned) {
                planned.freed = {5, 6};
            });
        ON_CALL(accept_move, accept_move(_)).WillByDefault(Return(true));
        ON_CALL(choose, choose(_)).WillByDefault(Return(0));
    }
};
}

TEST_F(DagMergePerturberTest, ANodeIsChosenThenOneOfItsMerges) {
    InSequence ordered;
    EXPECT_CALL(choose, choose(choice_options{.count = 10, .weights = {}})).WillOnce(Return(4));
    EXPECT_CALL(get_node, get_node(4)).WillOnce(Return(std::make_pair(&model, node_id{5})));
    EXPECT_CALL(pick_evaluations, pick_evaluations(listed))
        .WillOnce(Return(std::vector<evaluation*>{&evaluated}));
    EXPECT_CALL(list_merges, list_merges(Ref(model), 5, std::vector<evaluation*>{&evaluated}))
        .WillOnce(Return(merges));
    EXPECT_CALL(choose, choose(choice_options{.count = 2, .weights = {}})).WillOnce(Return(1));
    EXPECT_CALL(merge_nodes, merge_nodes(Ref(model), std::vector<dag_usage>{under_nine}, 8, _));
    EXPECT_TRUE(sut.perturb_merge(model));
}

TEST_F(DagMergePerturberTest, TheCascadeIsPlannedFromTheNodeWithTheUsagesMovedAndItsFreedNodesAreTheGain) {
    InSequence ordered;
    EXPECT_CALL(plan_cascade, plan_cascade(Ref(model), 5, _, _))
        .WillOnce([](const expression&, node_id, dag_simulation& simulated, dag_write_plan& planned) {
            EXPECT_EQ(simulated.usage_changes, (std::unordered_map<node_id, long long>{{3, 2}, {5, -2}}));
            planned.freed = {5, 6};
            planned.helper_nodes_freed = 4;
        });
    EXPECT_CALL(accept_move, accept_move(6)).WillOnce(Return(true));
    EXPECT_CALL(merge_nodes, merge_nodes(Ref(model), _, 3, listed));
    sut.perturb_merge(model);
}

TEST_F(DagMergePerturberTest, ARefusedMoveChangesNothing) {
    ON_CALL(accept_move, accept_move(_)).WillByDefault(Return(false));
    EXPECT_CALL(merge_nodes, merge_nodes(_, _, _, _)).Times(0);
    EXPECT_FALSE(sut.perturb_merge(model));
}

TEST_F(DagMergePerturberTest, ANodeWithNoMergeChangesNothing) {
    ON_CALL(list_merges, list_merges(_, _, _)).WillByDefault(Return(std::vector<dag_merge>{}));
    EXPECT_CALL(merge_nodes, merge_nodes(_, _, _, _)).Times(0);
    EXPECT_FALSE(sut.perturb_merge(model));
}

TEST_F(DagMergePerturberTest, NoListedNodeChangesNothing) {
    ON_CALL(get_node_count, get_node_count()).WillByDefault(Return(0));
    EXPECT_CALL(merge_nodes, merge_nodes(_, _, _, _)).Times(0);
    EXPECT_FALSE(sut.perturb_merge(model));
}
