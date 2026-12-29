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
struct MockChoose {
    MOCK_METHOD(size_t, choose, (const choice_options&));
};

// Shared syntax 1 = f(2, 3) and 2 = f(3, 4), where 3 and 4 are params: 3 is read by 1 and by 2. The store lists 1,
// 2, 3 and 4, and 1 is read by two roots. A root weighs the distinct nodes the walk finds below it, capped at 4, times
// its heat; by default every node has the most heat and the walk finds 4 nodes. At a call, the cut takes everything
// below with odds 100 * 1000, stops with 900 * 200 and grows with 900 * 800; a child of two is taken with odds 800
// against 1200. The choices are answered from `answers` in turn, then 0 once those run out (the first node, and the
// whole subtree).
struct DagRandomCutMakerTest : public ::testing::Test {
    NiceMock<MockGetNodeCount> get_node_count;
    NiceMock<MockGetNode> get_node;
    NiceMock<MockGetHeat> get_heat;
    NiceMock<MockGetUsages> get_usages;
    NiceMock<MockWalkNodes> walk_nodes;
    NiceMock<MockChoose> choose;
    dag_random_cut_maker<NiceMock<MockGetNodeCount>, NiceMock<MockGetNode>, NiceMock<MockGetHeat>,
                         NiceMock<MockGetUsages>, NiceMock<MockWalkNodes>, NiceMock<MockChoose>>
        sut{get_node_count, get_node, get_heat, get_usages, walk_nodes, choose, 4, 100, 200, 800, 6};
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
        {2, {dag_usage{.parent = 1, .slot = 0}}},
        {3, {dag_usage{.parent = 1, .slot = 1}, dag_usage{.parent = 2, .slot = 0}}}};
    std::deque<size_t> answers;

    void SetUp() override {
        ON_CALL(get_node_count, get_node_count()).WillByDefault([this]() { return listed.size(); });
        ON_CALL(get_node, get_node(_)).WillByDefault([this](size_t index) { return listed.at(index); });
        ON_CALL(get_heat, get_heat(_)).WillByDefault(Return(k_core_max_heat));
        ON_CALL(get_usages, get_usages(_)).WillByDefault([this](node_id id) -> const std::set<dag_usage>& {
            return usages.at(id);
        });
        ON_CALL(walk_nodes, walk_nodes(_, _, _, _)).WillByDefault(Return(dag_walk{.inside = {1, 2, 3, 4},
                                                                                  .stopped = {}}));
        ON_CALL(choose, choose(_)).WillByDefault([this](const choice_options&) {
            if (answers.empty()) return size_t{0};
            const size_t next = answers.front();
            answers.pop_front();
            return next;
        });
    }
};

}

TEST_F(DagRandomCutMakerTest, AnEmptyStoreGivesNoCut) {
    listed.clear();
    EXPECT_FALSE(sut.make_cut(model).has_value());
}

TEST_F(DagRandomCutMakerTest, TheRootIsChosenAmongEveryListedNodeWeighingTheDistinctNodesBelowItTimesItsHeat) {
    EXPECT_CALL(walk_nodes, walk_nodes(_, _, _, _)).Times(AnyNumber());
    EXPECT_CALL(get_heat, get_heat(_)).Times(AnyNumber());
    EXPECT_CALL(choose, choose(_)).Times(AnyNumber());
    EXPECT_CALL(walk_nodes, walk_nodes(_, 1, Eq(std::unordered_set<node_id>{}), 4))
        .WillOnce(Return(dag_walk{.inside = {1, 2, 3}, .stopped = {}}));
    EXPECT_CALL(get_heat, get_heat(2)).WillRepeatedly(Return(2));
    EXPECT_CALL(choose, choose(choice_options{.count = 4, .weights = {192, 8, 256, 256}})).WillOnce(Return(1));
    EXPECT_EQ(sut.make_cut(model).value().cut.root, 2u);
}

TEST_F(DagRandomCutMakerTest, ALoneNodeIsTheRootWithoutAChoice) {
    listed = {{&model, 3}};
    EXPECT_CALL(choose, choose(_)).Times(0);
    EXPECT_EQ(sut.make_cut(model).value().cut, (cut{.expression = &model, .root = 3, .frontier = {}}));
}

TEST_F(DagRandomCutMakerTest, ACallChoosesToTakeEverythingStopOrGrow) {
    listed = {{&model, 2}};
    EXPECT_CALL(choose, choose(choice_options{.count = 3, .weights = {100000, 180000, 720000}})).WillOnce(Return(0));
    EXPECT_EQ(sut.make_cut(model).value().cut, (cut{.expression = &model, .root = 2, .frontier = {}}));
}

TEST_F(DagRandomCutMakerTest, StoppingSeversEveryChild) {
    listed = {{&model, 2}};
    answers = {1};
    EXPECT_EQ(sut.make_cut(model).value().cut, (cut{.expression = &model, .root = 2, .frontier = {3, 4}}));
}

TEST_F(DagRandomCutMakerTest, GrowingChoosesForEachChildWhetherToTakeIt) {
    listed = {{&model, 2}};
    answers = {2, 1, 1};
    EXPECT_CALL(choose, choose(choice_options{.count = 2, .weights = {800, 1200}})).Times(2);
    EXPECT_CALL(choose, choose(choice_options{.count = 3, .weights = {100000, 180000, 720000}}));
    EXPECT_EQ(sut.make_cut(model).value().cut, (cut{.expression = &model, .root = 2, .frontier = {3, 4}}));
}

TEST_F(DagRandomCutMakerTest, ATakenChildGrowsInTurn) {
    answers = {0, 2, 0, 2, 0, 1};
    EXPECT_EQ(sut.make_cut(model).value().cut, (cut{.expression = &model, .root = 1, .frontier = {4}}));
}

TEST_F(DagRandomCutMakerTest, ANodeReachedByTwoPathsIsDecidedOnceTheFirstTimeItIsMet) {
    answers = {0, 2, 0, 2, 1, 1};
    EXPECT_CALL(choose, choose(_)).Times(6);
    sut.make_cut(model);
}

TEST_F(DagRandomCutMakerTest, StoppingAndGrowingAreOneWhenNoChildIsLeftToDecide) {
    dag_random_cut_maker<NiceMock<MockGetNodeCount>, NiceMock<MockGetNode>, NiceMock<MockGetHeat>,
                         NiceMock<MockGetUsages>, NiceMock<MockWalkNodes>, NiceMock<MockChoose>>
        shallow{get_node_count, get_node, get_heat, get_usages, walk_nodes, choose, 4, 100, 200, 800, 1};
    listed = {{&model, 2}};
    EXPECT_CALL(choose, choose(choice_options{.count = 2, .weights = {100000, 900000}})).WillOnce(Return(1));
    EXPECT_EQ(shallow.make_cut(model).value().cut, (cut{.expression = &model, .root = 2, .frontier = {3, 4}}));
}

TEST_F(DagRandomCutMakerTest, AnOptionOfNoOddsIsNoOption) {
    dag_random_cut_maker<NiceMock<MockGetNodeCount>, NiceMock<MockGetNode>, NiceMock<MockGetHeat>,
                         NiceMock<MockGetUsages>, NiceMock<MockWalkNodes>, NiceMock<MockChoose>>
        never_whole{get_node_count, get_node, get_heat, get_usages, walk_nodes, choose, 4, 0, 200, 800, 6};
    listed = {{&model, 2}};
    EXPECT_CALL(choose, choose(choice_options{.count = 2, .weights = {200000, 800000}})).WillOnce(Return(0));
    EXPECT_EQ(never_whole.make_cut(model).value().cut, (cut{.expression = &model, .root = 2, .frontier = {3, 4}}));
}

TEST_F(DagRandomCutMakerTest, AChildIsTakenWithoutAChoiceWhenItsOddsFillTheWhole) {
    dag_random_cut_maker<NiceMock<MockGetNodeCount>, NiceMock<MockGetNode>, NiceMock<MockGetHeat>,
                         NiceMock<MockGetUsages>, NiceMock<MockWalkNodes>, NiceMock<MockChoose>>
        greedy{get_node_count, get_node, get_heat, get_usages, walk_nodes, choose, 4, 100, 600, 2000, 6};
    listed = {{&model, 2}};
    answers = {2};
    EXPECT_CALL(choose, choose(_)).Times(1);
    EXPECT_EQ(greedy.make_cut(model).value().cut, (cut{.expression = &model, .root = 2, .frontier = {}}));
}

TEST_F(DagRandomCutMakerTest, EveryUsageOfTheRootIsTakenWithoutAChoice) {
    EXPECT_EQ(sut.make_cut(model).value().usages,
              (std::vector<dag_usage>{dag_usage{.parent = std::nullopt, .slot = 0},
                                      dag_usage{.parent = std::nullopt, .slot = 1}}));
}
