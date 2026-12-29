#include <cstddef>
#include <optional>
#include <unordered_set>
#include <utility>
#include <vector>
#include <gmock/gmock.h>
#include <gtest/gtest.h>
#include "infrastructure/dag_root_chooser.hpp"
#include "infrastructure/reach_store.hpp"
#include "value_objects/dag_walk.hpp"

namespace {

using ::testing::_;
using ::testing::Eq;
using ::testing::NiceMock;
using ::testing::Return;

using odds_t = std::vector<size_t>;

struct MockGetNodeCount {
    MOCK_METHOD(size_t, get_node_count, (), (const));
};
struct MockGetNode {
    MOCK_METHOD((std::pair<expression*, node_id>), get_node, (size_t), (const));
};
struct MockGetHeat {
    MOCK_METHOD(size_t, get_heat, (node_id), (const));
};
struct MockWalkNodes {
    MOCK_METHOD(dag_walk, walk_nodes, (const expression&, node_id, const std::unordered_set<node_id>&, size_t),
                (const));
};
struct MockChooseOdds {
    MOCK_METHOD(size_t, choose_odds, (const odds_t&));
};

// The store lists nodes 1 to 4 of one expression; a root weighs the distinct nodes the walk finds below it, capped at
// 4, times its heat. By default every node has the most heat and the walk finds 4 nodes.
struct DagRootChooserTest : public ::testing::Test {
    NiceMock<MockGetNodeCount> get_node_count;
    NiceMock<MockGetNode> get_node;
    NiceMock<MockGetHeat> get_heat;
    NiceMock<MockWalkNodes> walk_nodes;
    NiceMock<MockChooseOdds> choose_odds;
    dag_root_chooser<NiceMock<MockGetNodeCount>, NiceMock<MockGetNode>, NiceMock<MockGetHeat>, NiceMock<MockWalkNodes>,
                     NiceMock<MockChooseOdds>>
        sut{get_node_count, get_node, get_heat, walk_nodes, choose_odds, 4};
    expression model{.parameter_count = 0, .roots = {}, .nodes = {}};
    std::vector<std::pair<expression*, node_id>> listed{{&model, 1}, {&model, 2}, {&model, 3}, {&model, 4}};

    void SetUp() override {
        ON_CALL(get_node_count, get_node_count()).WillByDefault([this]() { return listed.size(); });
        ON_CALL(get_node, get_node(_)).WillByDefault([this](size_t index) { return listed.at(index); });
        ON_CALL(get_heat, get_heat(_)).WillByDefault(Return(k_core_max_heat));
        ON_CALL(walk_nodes, walk_nodes(_, _, _, _))
            .WillByDefault(Return(dag_walk{.inside = {1, 2, 3, 4, 5}, .stopped = {}}));
    }
};

}

TEST_F(DagRootChooserTest, AnEmptyStoreGivesNoRoot) {
    listed.clear();
    EXPECT_FALSE(sut.choose_root().has_value());
}

TEST_F(DagRootChooserTest, EveryListedNodeIsAnOptionWeighingTheDistinctNodesBelowItUpToTheCapTimesItsHeat) {
    ON_CALL(walk_nodes, walk_nodes(_, 1, Eq(std::unordered_set<node_id>{}), 4))
        .WillByDefault(Return(dag_walk{.inside = {1, 2, 3}, .stopped = {}}));
    ON_CALL(get_heat, get_heat(2)).WillByDefault(Return(2));
    EXPECT_CALL(choose_odds, choose_odds(odds_t{192, 8, 256, 256})).WillOnce(Return(1));
    EXPECT_EQ(sut.choose_root(), (std::optional<std::pair<expression*, node_id>>({&model, 2})));
}
