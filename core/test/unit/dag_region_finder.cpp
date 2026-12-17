#include <memory>
#include <stdexcept>
#include <unordered_set>
#include <gmock/gmock.h>
#include <gtest/gtest.h>
#include "infrastructure/dag_region_finder.hpp"

namespace {

using ::testing::_;
using ::testing::Eq;
using ::testing::NiceMock;
using ::testing::Ref;
using ::testing::Return;

struct MockWalkNodes {
    MOCK_METHOD(dag_walk, walk_stopping, (const expression&, node_id, const std::unordered_set<node_id>&), (const));
    dag_walk walk_nodes(const expression& e, node_id root, const std::unordered_set<node_id>& stops) const {
        return walk_stopping(e, root, stops);
    }
};

// An expression with a call g(p0, h()) over nodes: 1 = p0, 2 = h(), 3 = g(1, 2), and 4 = k(3), a call with a child.
struct DagRegionFinderTest : public ::testing::Test {
    NiceMock<MockWalkNodes> walk_nodes;
    dag_region_finder<NiceMock<MockWalkNodes>> sut{walk_nodes};
    std::shared_ptr<const function_definition> named = std::make_shared<const function_definition>(
        function_definition{.name = "f", .parameter_count = 0, .callable = {}, .expression = nullptr});
    expression searched{.parameter_count = 1, .roots = {4}, .nodes = {}};

    void SetUp() override {
        searched.nodes.emplace(1, node{.content = node::param{.index = 0}});
        searched.nodes.emplace(2, node{.content = node::call{.definition = named, .children = {}}});
        searched.nodes.emplace(3, node{.content = node::call{.definition = named, .children = {1, 2}}});
        searched.nodes.emplace(4, node{.content = node::call{.definition = named, .children = {3}}});
    }
};

}

TEST_F(DagRegionFinderTest, TheWalkFromTheRootStoppingAtTheFrontierGivesTheInteriorAndTheEdges) {
    EXPECT_CALL(walk_nodes, walk_stopping(Ref(searched), 4, Eq(std::unordered_set<node_id>{1, 2})))
        .WillOnce(Return(dag_walk{.inside = {4, 3}, .stopped = {1, 2}}));
    EXPECT_EQ(sut.find_region(cut{.expression = &searched, .root = 4, .frontier = {2, 1}}),
              (cut_region{.interior = {4, 3}, .edges = {1, 2}, .reads_arguments = false}));
}

TEST_F(DagRegionFinderTest, AParamInsideMakesTheCutReadTheArguments) {
    ON_CALL(walk_nodes, walk_stopping(_, _, _)).WillByDefault(Return(dag_walk{.inside = {3, 1}, .stopped = {2}}));
    EXPECT_TRUE(sut.find_region(cut{.expression = &searched, .root = 3, .frontier = {2}}).reads_arguments);
}

TEST_F(DagRegionFinderTest, ANullaryCallInsideMakesTheCutReadTheArguments) {
    ON_CALL(walk_nodes, walk_stopping(_, _, _)).WillByDefault(Return(dag_walk{.inside = {3, 2}, .stopped = {1}}));
    EXPECT_TRUE(sut.find_region(cut{.expression = &searched, .root = 3, .frontier = {1}}).reads_arguments);
}

#ifdef DEBUG
TEST_F(DagRegionFinderTest, AFrontierHoldingTheRootIsRejected) {
    EXPECT_THROW(sut.find_region(cut{.expression = &searched, .root = 3, .frontier = {3}}), std::logic_error);
}

TEST_F(DagRegionFinderTest, AFrontierNodeTheWalkNeverMeetsIsRejected) {
    ON_CALL(walk_nodes, walk_stopping(_, _, _)).WillByDefault(Return(dag_walk{.inside = {3, 1, 2}, .stopped = {}}));
    EXPECT_THROW(sut.find_region(cut{.expression = &searched, .root = 3, .frontier = {4}}), std::logic_error);
}
#endif
