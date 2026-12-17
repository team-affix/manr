#include <memory>
#include <unordered_set>
#include <gtest/gtest.h>
#include "infrastructure/dag_node_walker.hpp"

namespace {

// Shared syntax f(g(p0, h()), g(p0, h()) read again, p1) over nodes: 1 = p0, 2 = h(), 3 = g(1, 2), 4 = p1,
// 5 = f(3, 3, 4), and 6 = k(3, 1), which also reads 3 and 1.
struct DagNodeWalkerTest : public ::testing::Test {
    dag_node_walker sut;
    std::shared_ptr<const function_definition> named = std::make_shared<const function_definition>(
        function_definition{.name = "f", .parameter_count = 0, .callable = {}, .expression = nullptr});
    expression walked{.parameter_count = 2, .roots = {5, 6}, .nodes = {}};

    void SetUp() override {
        walked.nodes.emplace(1, node{.content = node::param{.index = 0}});
        walked.nodes.emplace(2, node{.content = node::call{.definition = named, .children = {}}});
        walked.nodes.emplace(3, node{.content = node::call{.definition = named, .children = {1, 2}}});
        walked.nodes.emplace(4, node{.content = node::param{.index = 1}});
        walked.nodes.emplace(5, node{.content = node::call{.definition = named, .children = {3, 3, 4}}});
        walked.nodes.emplace(6, node{.content = node::call{.definition = named, .children = {3, 1}}});
    }
};

}

TEST_F(DagNodeWalkerTest, EachNodeIsVisitedOnceBeforeItsChildrenLeftToRight) {
    EXPECT_EQ(sut.walk_nodes(walked, 5, {}), (dag_walk{.inside = {5, 3, 1, 2, 4}, .stopped = {}}));
}

TEST_F(DagNodeWalkerTest, StopsAreRecordedOnceInTheOrderFirstMetAndNotGoneBelow) {
    EXPECT_EQ(sut.walk_nodes(walked, 5, {4, 3}), (dag_walk{.inside = {5}, .stopped = {3, 4}}));
}

TEST_F(DagNodeWalkerTest, ANodeBelowAStopIsStillVisitedThroughAnotherPath) {
    EXPECT_EQ(sut.walk_nodes(walked, 6, {3}), (dag_walk{.inside = {6, 1}, .stopped = {3}}));
}

TEST_F(DagNodeWalkerTest, TheWalkGoesThroughNoMoreThanTheLimit) {
    EXPECT_EQ(sut.walk_nodes(walked, 5, {}, 3).inside, (std::vector<node_id>{5, 3, 1}));
}

TEST_F(DagNodeWalkerTest, ALeafWalksAlone) {
    EXPECT_EQ(sut.walk_nodes(walked, 4, {}), (dag_walk{.inside = {4}, .stopped = {}}));
}
