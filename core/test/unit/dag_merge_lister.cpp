#include <set>
#include <unordered_set>
#include <vector>
#include <gmock/gmock.h>
#include <gtest/gtest.h>
#include "infrastructure/dag_merge_lister.hpp"
#include "value_objects/dag_walk.hpp"

namespace {

using ::testing::_;
using ::testing::NiceMock;
using ::testing::Ref;
using ::testing::Return;
using ::testing::ReturnRef;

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

// Node 5's partners are 3 and 8. Node 5 is read by 9 and 4; the partner 8 reaches 4, so a usage under 4 would make a
// cycle, and 3 reaches neither.
struct DagMergeListerTest : public ::testing::Test {
    NiceMock<MockFindPartners> find_partners;
    NiceMock<MockGetUsages> get_usages;
    NiceMock<MockWalkNodes> walk_nodes;
    dag_merge_lister<NiceMock<MockFindPartners>, NiceMock<MockGetUsages>, NiceMock<MockWalkNodes>> sut{
        find_partners, get_usages, walk_nodes};
    expression model{.parameter_count = 1, .roots = {9}, .nodes = {}};
    evaluation evaluated{.expression = nullptr, .arguments = {}, .records = {}, .owners = {}};
    std::vector<evaluation*> evaluations{&evaluated};
    dag_usage under_nine{.parent = 9, .slot = 0};
    dag_usage under_four{.parent = 4, .slot = 1};
    std::set<dag_usage> usages{under_nine, under_four};

    void SetUp() override {
        ON_CALL(find_partners, find_partners(_, _, _)).WillByDefault(Return(std::vector<node_id>{3, 8}));
        ON_CALL(get_usages, get_usages(5)).WillByDefault(ReturnRef(usages));
        ON_CALL(walk_nodes, walk_nodes(_, 3, _, _)).WillByDefault(Return(dag_walk{.inside = {3, 1}, .stopped = {}}));
        ON_CALL(walk_nodes, walk_nodes(_, 8, _, _)).WillByDefault(Return(dag_walk{.inside = {8, 4}, .stopped = {}}));
    }
};

}

TEST_F(DagMergeListerTest, ThePartnersAreFoundForTheNodeInEveryEvaluation) {
    EXPECT_CALL(find_partners, find_partners(Ref(model), 5, evaluations));
    sut.list_merges(model, 5, evaluations);
}

TEST_F(DagMergeListerTest, EveryPartnerIsAMergeTakingEveryUsageWhoseParentItDoesNotReach) {
    EXPECT_EQ(sut.list_merges(model, 5, evaluations),
              (std::vector<dag_merge>{dag_merge{.partner = 3, .usages = {under_four, under_nine}},
                                      dag_merge{.partner = 8, .usages = {under_nine}}}));
}

TEST_F(DagMergeListerTest, APartnerLeftNoUsageIsNoMerge) {
    ON_CALL(walk_nodes, walk_nodes(_, 3, _, _)).WillByDefault(Return(dag_walk{.inside = {3, 4, 9}, .stopped = {}}));
    ON_CALL(walk_nodes, walk_nodes(_, 8, _, _)).WillByDefault(Return(dag_walk{.inside = {8, 4, 9}, .stopped = {}}));
    EXPECT_TRUE(sut.list_merges(model, 5, evaluations).empty());
}

TEST_F(DagMergeListerTest, ARootUsageIsAlwaysTaken) {
    const dag_usage root{.parent = std::nullopt, .slot = 0};
    std::set<dag_usage> rooted{root};
    ON_CALL(get_usages, get_usages(5)).WillByDefault(ReturnRef(rooted));
    ON_CALL(walk_nodes, walk_nodes(_, _, _, _)).WillByDefault(Return(dag_walk{.inside = {3, 4, 8, 9}, .stopped = {}}));
    EXPECT_EQ(sut.list_merges(model, 5, evaluations).size(), 2u);
}

TEST_F(DagMergeListerTest, NoEvaluationGivesNoMergeAndFindsNoPartner) {
    EXPECT_CALL(find_partners, find_partners(_, _, _)).Times(0);
    EXPECT_TRUE(sut.list_merges(model, 5, {}).empty());
}
