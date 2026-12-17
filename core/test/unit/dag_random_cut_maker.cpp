#include <cstddef>
#include <deque>
#include <map>
#include <memory>
#include <optional>
#include <set>
#include <unordered_set>
#include <utility>
#include <vector>
#include <gmock/gmock.h>
#include <gtest/gtest.h>
#include "infrastructure/dag_random_cut_maker.hpp"
#include "value_objects/dag_walk.hpp"

namespace {

using ::testing::_;
using ::testing::AnyNumber;
using ::testing::Eq;
using ::testing::NiceMock;
using ::testing::Return;

struct MockGetNodeCount {
    MOCK_METHOD(size_t, get_node_count, (), (const));
};
struct MockGetNode {
    MOCK_METHOD((std::pair<expression*, node_id>), get_node, (size_t), (const));
};
struct MockGetHeat {
    MOCK_METHOD(size_t, get_heat, (node_id), (const));
};
struct MockGetUsages {
    MOCK_METHOD(const std::set<dag_usage>&, get_usages, (node_id), (const));
};
struct MockWalkNodes {
    MOCK_METHOD(dag_walk, walk_nodes, (const expression&, node_id, const std::unordered_set<node_id>&, size_t),
                (const));
};
struct MockDraw {
    MOCK_METHOD(size_t, draw, (size_t));
};

// Shared syntax 1 = f(2, 3) and 2 = g(3, 4), where 3 and 4 are params: 3 is read by 1 and by 2. The store lists 1,
// 2, 3 and 4, and 1 is read by two roots. A node is drawn out of 4 and kept if a draw out of the cap times the most
// heat, 4 * 64 = 256, falls under the distinct nodes the walk finds below it, capped at 4, times its heat. By default
// the first node is drawn and kept, every node has the most heat, and the walk finds 4 nodes. A whole subtree is
// taken below 100 thousandths and a node stops below 200; otherwise each child is taken with mean 800 over the child
// count, out of 2000 for two children. The draws out of 1000 and 2000 come from `thousands` and `two_thousands` in
// turn, 999 and 1999 (neither, and sever) once those run out. Every usage is taken below 300 thousandths.
struct DagRandomCutMakerTest : public ::testing::Test {
    NiceMock<MockGetNodeCount> get_node_count;
    NiceMock<MockGetNode> get_node;
    NiceMock<MockGetHeat> get_heat;
    NiceMock<MockGetUsages> get_usages;
    NiceMock<MockWalkNodes> walk_nodes;
    NiceMock<MockDraw> draw;
    dag_random_cut_maker<NiceMock<MockGetNodeCount>, NiceMock<MockGetNode>, NiceMock<MockGetHeat>,
                         NiceMock<MockGetUsages>, NiceMock<MockWalkNodes>, NiceMock<MockDraw>>
        sut{get_node_count, get_node, get_heat, get_usages, walk_nodes, draw, 4, 100, 200, 800, 6, 300};
    std::shared_ptr<const function_definition> f = std::make_shared<const function_definition>(
        function_definition{.name = "f", .parameter_count = 2, .callable = {}, .expression = nullptr});
    expression model{.parameter_count = 2,
                     .roots = {1, 1},
                     .nodes = {{1, node{.content = node::call{.definition = f, .children = {2, 3}}}},
                               {2, node{.content = node::call{.definition = f, .children = {3, 4}}}},
                               {3, node{.content = node::param{.index = 0}}},
                               {4, node{.content = node::param{.index = 1}}}}};
    std::vector<std::pair<expression*, node_id>> listed{{&model, 1}, {&model, 2}, {&model, 3}, {&model, 4}};
    std::map<node_id, std::set<dag_usage>> usages{
        {1, {dag_usage{.parent = std::nullopt, .slot = 0}, dag_usage{.parent = std::nullopt, .slot = 1}}},
        {2, {dag_usage{.parent = 1, .slot = 0}}}};
    std::deque<size_t> thousands;
    std::deque<size_t> two_thousands;

    static size_t take_next(std::deque<size_t>& drawn, size_t otherwise) {
        if (drawn.empty()) return otherwise;
        const size_t next = drawn.front();
        drawn.pop_front();
        return next;
    }
    void SetUp() override {
        ON_CALL(get_node_count, get_node_count()).WillByDefault([this]() { return listed.size(); });
        ON_CALL(get_node, get_node(_)).WillByDefault([this](size_t index) { return listed.at(index); });
        ON_CALL(get_heat, get_heat(_)).WillByDefault(Return(k_core_max_heat));
        ON_CALL(get_usages, get_usages(_)).WillByDefault([this](node_id id) -> const std::set<dag_usage>& {
            return usages.at(id);
        });
        ON_CALL(walk_nodes, walk_nodes(_, _, _, _)).WillByDefault(Return(dag_walk{.inside = {1, 2, 3, 4},
                                                                                  .stopped = {}}));
        ON_CALL(draw, draw(4)).WillByDefault(Return(0));
        ON_CALL(draw, draw(256)).WillByDefault(Return(0));
        ON_CALL(draw, draw(1000)).WillByDefault([this](size_t) { return take_next(thousands, 999); });
        ON_CALL(draw, draw(2000)).WillByDefault([this](size_t) { return take_next(two_thousands, 1999); });
        EXPECT_CALL(draw, draw(_)).Times(AnyNumber());
    }
};

}

TEST_F(DagRandomCutMakerTest, AnEmptyStoreGivesNoCut) {
    listed.clear();
    EXPECT_FALSE(sut.make_cut(model).has_value());
}

TEST_F(DagRandomCutMakerTest, ARootIsKeptWithChanceTheDistinctNodesBelowItTimesItsHeat) {
    EXPECT_CALL(walk_nodes, walk_nodes(_, 1, Eq(std::unordered_set<node_id>{}), 4))
        .WillOnce(Return(dag_walk{.inside = {1, 2, 3}, .stopped = {}}))
        .WillOnce(Return(dag_walk{.inside = {1, 2, 3}, .stopped = {}}));
    EXPECT_CALL(draw, draw(256)).WillOnce(Return(192)).WillOnce(Return(191));
    EXPECT_EQ(sut.make_cut(model).value().cut.root, 1u);
}

TEST_F(DagRandomCutMakerTest, ANodeReachedByTwoPathsIsDecidedOnceTheFirstTimeItIsMet) {
    two_thousands = {200, 1999};
    const dag_cut made = sut.make_cut(model).value();
    EXPECT_EQ(made.cut, (cut{.expression = &model, .root = 1, .frontier = {3, 4}}));
}

TEST_F(DagRandomCutMakerTest, EveryUsageOfTheRootIsTakenUnderItsChance) {
    thousands = {999, 999, 299};
    EXPECT_EQ(sut.make_cut(model).value().usages,
              (std::vector<dag_usage>{dag_usage{.parent = std::nullopt, .slot = 0},
                                      dag_usage{.parent = std::nullopt, .slot = 1}}));
}

TEST_F(DagRandomCutMakerTest, OtherwiseOneUsageIsDrawnAlike) {
    thousands = {999, 999, 300};
    EXPECT_CALL(draw, draw(2)).WillOnce(Return(1));
    EXPECT_EQ(sut.make_cut(model).value().usages,
              (std::vector<dag_usage>{dag_usage{.parent = std::nullopt, .slot = 1}}));
}

TEST_F(DagRandomCutMakerTest, ARootWithOneUsageTakesItWithoutADraw) {
    listed = {{&model, 2}};
    EXPECT_CALL(draw, draw(1)).WillOnce(Return(0));
    thousands = {999, 999};
    EXPECT_CALL(draw, draw(1000)).Times(2);
    EXPECT_EQ(sut.make_cut(model).value().usages, (std::vector<dag_usage>{dag_usage{.parent = 1, .slot = 0}}));
}
