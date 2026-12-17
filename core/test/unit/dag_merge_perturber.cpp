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
using ::testing::AnyNumber;
using ::testing::InSequence;
using ::testing::NiceMock;
using ::testing::Ref;
using ::testing::Return;
using ::testing::ReturnRef;

struct MockGetNodeCount {
    MOCK_METHOD(size_t, get_node_count, (), (const));
};
struct MockGetNode {
    MOCK_METHOD((std::pair<expression*, node_id>), get_node, (size_t), (const));
};
struct MockListEvaluations {
    MOCK_METHOD((std::vector<std::pair<evaluation*, record*>>), list_evaluations, (const expression*), (const));
};
struct MockFindPartners {
    MOCK_METHOD(std::vector<node_id>, find_partners, (const expression&, node_id, const std::vector<evaluation*>&),
                (const));
};
struct MockGetUsages {
    MOCK_METHOD(const std::set<dag_usage>&, get_usages, (node_id), (const));
};
struct MockWalkNodes {
    MOCK_METHOD(dag_walk, walk_nodes, (const expression&, node_id, const std::unordered_set<node_id>&, size_t),
                (const));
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
struct MockDraw {
    MOCK_METHOD(size_t, draw, (size_t));
};

// Ten nodes are listed; the draw of 4 gives node 5 of the model, whose partners are 3 and 8. Node 5 is read by 9 and
// 4; the partner 8 reaches 4, so a usage under 4 would make a cycle. The model is evaluated once. Draws are 0 unless a
// test says otherwise, so the drawn node is the one at 0, which is 5 too, its first partner 3 is chosen, and every
// usage is taken. The cascade frees 5 and 6, and the move is accepted.
struct DagMergePerturberTest : public ::testing::Test {
    NiceMock<MockGetNodeCount> get_node_count;
    NiceMock<MockGetNode> get_node;
    NiceMock<MockListEvaluations> list_evaluations;
    NiceMock<MockFindPartners> find_partners;
    NiceMock<MockGetUsages> get_usages;
    NiceMock<MockWalkNodes> walk_nodes;
    NiceMock<MockPlanCascade> plan_cascade;
    NiceMock<MockAcceptMove> accept_move;
    NiceMock<MockMergeNodes> merge_nodes;
    NiceMock<MockDraw> draw;
    dag_merge_perturber<NiceMock<MockGetNodeCount>, NiceMock<MockGetNode>, NiceMock<MockListEvaluations>,
                        NiceMock<MockFindPartners>, NiceMock<MockGetUsages>, NiceMock<MockWalkNodes>,
                        NiceMock<MockPlanCascade>, NiceMock<MockAcceptMove>, NiceMock<MockMergeNodes>,
                        NiceMock<MockDraw>>
        sut{get_node_count, get_node,     list_evaluations, find_partners, get_usages,
            walk_nodes,     plan_cascade, accept_move,      merge_nodes,   draw,
            500};
    expression model{.parameter_count = 1, .roots = {9}, .nodes = {}};
    evaluation evaluated{.expression = nullptr, .arguments = {}, .records = {}, .owners = {}};
    record root{.outputs = {}, .steps = 0, .evaluations = {}};
    std::vector<std::pair<evaluation*, record*>> listed{{&evaluated, &root}};
    dag_usage under_nine{.parent = 9, .slot = 0};
    dag_usage under_four{.parent = 4, .slot = 1};
    std::set<dag_usage> usages{under_nine, under_four};
    std::set<dag_usage> one_usage{under_nine};

    void SetUp() override {
        ON_CALL(get_node_count, get_node_count()).WillByDefault(Return(10));
        ON_CALL(get_node, get_node(_)).WillByDefault(Return(std::make_pair(&model, node_id{5})));
        ON_CALL(list_evaluations, list_evaluations(_)).WillByDefault(Return(listed));
        ON_CALL(find_partners, find_partners(_, _, _)).WillByDefault(Return(std::vector<node_id>{3, 8}));
        ON_CALL(get_usages, get_usages(5)).WillByDefault(ReturnRef(usages));
        ON_CALL(walk_nodes, walk_nodes(_, 3, _, _)).WillByDefault(Return(dag_walk{.inside = {3, 1}, .stopped = {}}));
        ON_CALL(walk_nodes, walk_nodes(_, 8, _, _)).WillByDefault(Return(dag_walk{.inside = {8, 4}, .stopped = {}}));
        ON_CALL(plan_cascade, plan_cascade(_, _, _, _))
            .WillByDefault([](const expression&, node_id, dag_simulation&, dag_write_plan& planned) {
                planned.freed = {5, 6};
            });
        ON_CALL(accept_move, accept_move(_)).WillByDefault(Return(true));
        ON_CALL(draw, draw(_)).WillByDefault(Return(0));
    }
};

}

TEST_F(DagMergePerturberTest, ANodeIsDrawnThenAPartnerThenWhetherEveryUsageGoes) {
    InSequence ordered;
    EXPECT_CALL(draw, draw(10u)).WillOnce(Return(4));
    EXPECT_CALL(get_node, get_node(4)).WillOnce(Return(std::make_pair(&model, node_id{5})));
    EXPECT_CALL(find_partners, find_partners(Ref(model), 5, std::vector<evaluation*>{&evaluated}))
        .WillOnce(Return(std::vector<node_id>{3, 8}));
    EXPECT_CALL(draw, draw(2u)).WillOnce(Return(0));
    EXPECT_CALL(draw, draw(1000u)).WillOnce(Return(0));
    EXPECT_CALL(merge_nodes, merge_nodes(Ref(model), std::vector<dag_usage>{under_four, under_nine}, 3, _));
    EXPECT_TRUE(sut.perturb_merge(model));
}

TEST_F(DagMergePerturberTest, ADrawAtThePermilleTakesOneUsageDrawnAlike) {
    EXPECT_CALL(draw, draw(_)).Times(AnyNumber());
    EXPECT_CALL(draw, draw(1000u)).WillOnce(Return(500));
    EXPECT_CALL(draw, draw(2u)).WillOnce(Return(0)).WillOnce(Return(1));
    EXPECT_CALL(merge_nodes, merge_nodes(_, std::vector<dag_usage>{under_nine}, 3, _));
    sut.perturb_merge(model);
}

TEST_F(DagMergePerturberTest, ANodeWithOneUsageTakesItWithNoDraw) {
    EXPECT_CALL(draw, draw(_)).Times(AnyNumber());
    ON_CALL(get_usages, get_usages(5)).WillByDefault(ReturnRef(one_usage));
    EXPECT_CALL(draw, draw(1000u)).Times(0);
    EXPECT_CALL(merge_nodes, merge_nodes(_, std::vector<dag_usage>{under_nine}, 3, _));
    sut.perturb_merge(model);
}

TEST_F(DagMergePerturberTest, AUsageWhoseParentThePartnerReachesIsLeftOut) {
    ON_CALL(draw, draw(2u)).WillByDefault(Return(1));
    EXPECT_CALL(merge_nodes, merge_nodes(_, std::vector<dag_usage>{under_nine}, 8, _));
    sut.perturb_merge(model);
}

TEST_F(DagMergePerturberTest, WithEveryUsageLeftOutNothingChanges) {
    ON_CALL(get_usages, get_usages(5)).WillByDefault(ReturnRef(one_usage));
    ON_CALL(walk_nodes, walk_nodes(_, 3, _, _)).WillByDefault(Return(dag_walk{.inside = {3, 9}, .stopped = {}}));
    EXPECT_CALL(accept_move, accept_move(_)).Times(0);
    EXPECT_CALL(merge_nodes, merge_nodes(_, _, _, _)).Times(0);
    EXPECT_FALSE(sut.perturb_merge(model));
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

TEST_F(DagMergePerturberTest, ANodeWithNoPartnerChangesNothing) {
    ON_CALL(find_partners, find_partners(_, _, _)).WillByDefault(Return(std::vector<node_id>{}));
    EXPECT_CALL(merge_nodes, merge_nodes(_, _, _, _)).Times(0);
    EXPECT_FALSE(sut.perturb_merge(model));
}

TEST_F(DagMergePerturberTest, NoListedNodeOrNoEvaluationChangesNothing) {
    EXPECT_CALL(merge_nodes, merge_nodes(_, _, _, _)).Times(0);
    ON_CALL(list_evaluations, list_evaluations(_))
        .WillByDefault(Return(std::vector<std::pair<evaluation*, record*>>{}));
    EXPECT_FALSE(sut.perturb_merge(model));
    ON_CALL(get_node_count, get_node_count()).WillByDefault(Return(0));
    EXPECT_FALSE(sut.perturb_merge(model));
}
