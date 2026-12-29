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
#include "infrastructure/dag_cut_grower.hpp"

namespace {

using ::testing::_;
using ::testing::AnyNumber;
using ::testing::NiceMock;
using ::testing::Return;

struct MockGetUsages {
    MOCK_METHOD(const std::set<dag_usage>&, get_usages, (node_id), (const));
};
struct MockChooseOdds {
    MOCK_METHOD(size_t, choose_odds, (const std::vector<size_t>&));
};
using odds_t = std::vector<size_t>;

// Shared syntax 1 = f(2, 3) and 2 = f(3, 4), where 3 and 4 are params: 3 is read by 1 and by 2, and 1 is read by two
// roots. At a call, the cut takes everything below with odds 100 * 1000, stops with 900 * 200 and grows with
// 900 * 800; a child of two is taken with odds 800 against 1200. The choices are answered from `answers` in turn,
// then 0 once those run out (the whole subtree); an answer is the index of the way taken among all, as the odds
// chooser gives it.
struct DagCutGrowerTest : public ::testing::Test {
    NiceMock<MockGetUsages> get_usages;
    NiceMock<MockChooseOdds> choose_odds;
    dag_cut_grower<NiceMock<MockGetUsages>, NiceMock<MockChooseOdds>> sut{get_usages, choose_odds, 100, 200, 800, 6};
    std::shared_ptr<const function_definition> f = std::make_shared<const function_definition>(
        function_definition{.name = "f", .parameter_count = 2, .callable = {}, .expression = nullptr});
    expression model{.parameter_count = 2,
                     .roots = {1, 1},
                     .nodes = {{1, node{.content = node::call{.definition = f, .children = {2, 3}}}},
                               {2, node{.content = node::call{.definition = f, .children = {3, 4}}}},
                               {3, node{.content = node::param{.index = 0}}},
                               {4, node{.content = node::param{.index = 1}}}}};
    std::map<node_id, std::set<dag_usage>> usages{
        {1, {dag_usage{.parent = std::nullopt, .slot = 0}, dag_usage{.parent = std::nullopt, .slot = 1}}},
        {2, {dag_usage{.parent = 1, .slot = 0}}},
        {3, {dag_usage{.parent = 1, .slot = 1}, dag_usage{.parent = 2, .slot = 0}}}};
    std::deque<size_t> answers;

    void SetUp() override {
        ON_CALL(get_usages, get_usages(_)).WillByDefault([this](node_id id) -> const std::set<dag_usage>& {
            return usages.at(id);
        });
        ON_CALL(choose_odds, choose_odds(_)).WillByDefault([this](const odds_t&) {
            if (answers.empty()) return size_t{0};
            const size_t next = answers.front();
            answers.pop_front();
            return next;
        });
    }
};

}

TEST_F(DagCutGrowerTest, ALeafRootTakesNothingWithoutAChoice) {
    EXPECT_CALL(choose_odds, choose_odds(_)).Times(0);
    EXPECT_EQ(sut.grow_cut(model, 3).cut, (cut{.expression = &model, .root = 3, .frontier = {}}));
}

TEST_F(DagCutGrowerTest, ACallChoosesToTakeEverythingStopOrGrow) {
    EXPECT_CALL(choose_odds, choose_odds(odds_t{100000, 180000, 720000})).WillOnce(Return(0));
    EXPECT_EQ(sut.grow_cut(model, 2).cut, (cut{.expression = &model, .root = 2, .frontier = {}}));
}

TEST_F(DagCutGrowerTest, StoppingSeversEveryChild) {
    answers = {1};
    EXPECT_EQ(sut.grow_cut(model, 2).cut, (cut{.expression = &model, .root = 2, .frontier = {3, 4}}));
}

TEST_F(DagCutGrowerTest, GrowingChoosesForEachChildWhetherToTakeIt) {
    answers = {2, 1, 1};
    EXPECT_CALL(choose_odds, choose_odds(_)).Times(AnyNumber());
    EXPECT_CALL(choose_odds, choose_odds(odds_t{800, 1200})).Times(2);
    EXPECT_EQ(sut.grow_cut(model, 2).cut, (cut{.expression = &model, .root = 2, .frontier = {3, 4}}));
}

TEST_F(DagCutGrowerTest, ATakenChildGrowsInTurn) {
    answers = {2, 0, 2, 0, 1};
    EXPECT_EQ(sut.grow_cut(model, 1).cut, (cut{.expression = &model, .root = 1, .frontier = {4}}));
}

TEST_F(DagCutGrowerTest, ANodeReachedByTwoPathsIsDecidedOnceTheFirstTimeItIsMet) {
    answers = {2, 0, 2, 1, 1};
    EXPECT_CALL(choose_odds, choose_odds(_)).Times(5);
    EXPECT_EQ(sut.grow_cut(model, 1).cut, (cut{.expression = &model, .root = 1, .frontier = {3, 4}}));
}

TEST_F(DagCutGrowerTest, StoppingAndGrowingAreOneWayWhenNoChildIsLeftToDecide) {
    dag_cut_grower<NiceMock<MockGetUsages>, NiceMock<MockChooseOdds>> shallow{get_usages, choose_odds, 100, 200, 800, 1};
    EXPECT_CALL(choose_odds, choose_odds(odds_t{100000, 900000, 0})).WillOnce(Return(1));
    EXPECT_EQ(shallow.grow_cut(model, 2).cut, (cut{.expression = &model, .root = 2, .frontier = {3, 4}}));
}

TEST_F(DagCutGrowerTest, AChildOfOddsFillingTheWholeHasNoOddsOfBeingSevered) {
    dag_cut_grower<NiceMock<MockGetUsages>, NiceMock<MockChooseOdds>> greedy{get_usages, choose_odds, 100, 600, 2000, 6};
    answers = {2};
    EXPECT_CALL(choose_odds, choose_odds(_)).Times(AnyNumber());
    EXPECT_CALL(choose_odds, choose_odds(odds_t{2000, 0})).Times(2);
    EXPECT_EQ(greedy.grow_cut(model, 2).cut, (cut{.expression = &model, .root = 2, .frontier = {}}));
}

TEST_F(DagCutGrowerTest, EveryUsageOfTheRootIsTaken) {
    EXPECT_EQ(sut.grow_cut(model, 1).usages,
              (std::vector<dag_usage>{dag_usage{.parent = std::nullopt, .slot = 0},
                                      dag_usage{.parent = std::nullopt, .slot = 1}}));
}
