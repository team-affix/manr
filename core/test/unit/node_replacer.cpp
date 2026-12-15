#include <map>
#include <memory>
#include <optional>
#include <stdexcept>
#include <variant>
#include <gmock/gmock.h>
#include <gtest/gtest.h>
#include "infrastructure/node_replacer.hpp"

namespace {

using ::testing::_;
using ::testing::InSequence;
using ::testing::NiceMock;
using ::testing::Return;

struct MockGetParent {
    MOCK_METHOD(std::optional<node_id>, get_parent, (node_id), (const));
};
struct MockSetParent {
    MOCK_METHOD(void, set_parent, (node_id, node_id));
};
struct MockEraseParent {
    MOCK_METHOD(void, erase_parent, (node_id));
};

// e: 0 = and(1, 2), 1 = param 0, 2 = not(3), 3 = param 1; 4 = param 0 and 5 = true(), both unplaced. The store's
// parents are played by `parents`, which set_parent and erase_parent write.
struct NodeReplacerTest : public ::testing::Test {
    NiceMock<MockGetParent> get_parent;
    NiceMock<MockSetParent> set_parent;
    NiceMock<MockEraseParent> erase_parent;
    node_replacer<NiceMock<MockGetParent>, NiceMock<MockSetParent>, NiceMock<MockEraseParent>> sut{
        get_parent, set_parent, erase_parent};

    std::shared_ptr<const function_definition> and_definition = std::make_shared<const function_definition>(
        function_definition{.name = "and", .parameter_count = 2, .callable = {}, .expression = nullptr});
    std::shared_ptr<const function_definition> not_definition = std::make_shared<const function_definition>(
        function_definition{.name = "not", .parameter_count = 1, .callable = {}, .expression = nullptr});
    std::shared_ptr<const function_definition> true_definition = std::make_shared<const function_definition>(
        function_definition{.name = "true", .parameter_count = 0, .callable = {}, .expression = nullptr});
    expression e{.parameter_count = 2,
                 .roots = {0},
                 .nodes = {{0, node{.content = node::call{.definition = and_definition, .children = {1, 2}}}},
                           {1, node{.content = node::param{.index = 0}}},
                           {2, node{.content = node::call{.definition = not_definition, .children = {3}}}},
                           {3, node{.content = node::param{.index = 1}}},
                           {4, node{.content = node::param{.index = 0}}},
                           {5, node{.content = node::call{.definition = true_definition, .children = {}}}}}};
    std::map<node_id, node_id> parents{{1, 0}, {2, 0}, {3, 2}};

    void SetUp() override {
        ON_CALL(get_parent, get_parent(_)).WillByDefault([this](node_id id) -> std::optional<node_id> {
            if (!parents.contains(id)) return std::nullopt;
            return parents.at(id);
        });
        ON_CALL(set_parent, set_parent(_, _)).WillByDefault([this](node_id id, node_id parent) {
            parents[id] = parent;
        });
        ON_CALL(erase_parent, erase_parent(_)).WillByDefault([this](node_id id) { parents.erase(id); });
    }
    const std::vector<node_id>& children_of(node_id id) const {
        return std::get<node::call>(e.nodes.at(id).content).children;
    }
};

}

TEST_F(NodeReplacerTest, TheReplacedNodesParentIsReadFromTheStore) {
    EXPECT_CALL(get_parent, get_parent(3)).WillOnce(Return(std::optional<node_id>(2)));
    sut.replace_node(e, 3, 4);
}

TEST_F(NodeReplacerTest, ReplacingTheRootMakesTheReplacementTheRoot) {
    sut.replace_node(e, 0, 4);
    EXPECT_EQ(e.roots, (std::vector<node_id>{4}));
}

TEST_F(NodeReplacerTest, ReplacingALaterRootLeavesTheOthersInPlace) {
    e.roots.push_back(5);
    e.nodes.emplace(6, node{.content = node::param{.index = 1}});
    sut.replace_node(e, 5, 6);
    EXPECT_EQ(e.roots, (std::vector<node_id>{0, 6}));
}

TEST_F(NodeReplacerTest, ReplacingTheRootLeavesEveryNodeInPlace) {
    const expression before = e;
    sut.replace_node(e, 0, 4);
    EXPECT_EQ(e.nodes, before.nodes);
}

TEST_F(NodeReplacerTest, AReplacementTakingARootSlotHasItsParentErasedAndNoneSet) {
    EXPECT_CALL(erase_parent, erase_parent(4)).Times(1);
    EXPECT_CALL(set_parent, set_parent(_, _)).Times(0);
    sut.replace_node(e, 0, 4);
}

TEST_F(NodeReplacerTest, AChildOfTheRootReplacingItIsLeftWithNoParent) {
    sut.replace_node(e, 0, 2);
    EXPECT_EQ(e.roots, (std::vector<node_id>{2}));
    EXPECT_FALSE(parents.contains(2));
}

TEST_F(NodeReplacerTest, AFirstChildIsReplacedInItsParentsSlot) {
    sut.replace_node(e, 1, 4);
    EXPECT_EQ(children_of(0), (std::vector<node_id>{4, 2}));
}

TEST_F(NodeReplacerTest, ALaterChildIsReplacedInItsParentsSlot) {
    sut.replace_node(e, 2, 5);
    EXPECT_EQ(children_of(0), (std::vector<node_id>{1, 5}));
}

TEST_F(NodeReplacerTest, ADeeperChildIsReplacedInItsOwnParent) {
    sut.replace_node(e, 3, 4);
    EXPECT_EQ(children_of(2), (std::vector<node_id>{4}));
    EXPECT_EQ(children_of(0), (std::vector<node_id>{1, 2}));
}

TEST_F(NodeReplacerTest, TheReplacementTakesTheReplacedNodesParent) {
    InSequence order;
    EXPECT_CALL(get_parent, get_parent(3)).WillOnce(Return(std::optional<node_id>(2)));
    EXPECT_CALL(set_parent, set_parent(4, 2));
    EXPECT_CALL(erase_parent, erase_parent(_)).Times(0);
    sut.replace_node(e, 3, 4);
}

TEST_F(NodeReplacerTest, TheReplacedNodeKeepsItsParentEntryForTheCallerToErase) {
    sut.replace_node(e, 1, 4);
    EXPECT_EQ(parents, (std::map<node_id, node_id>{{1, 0}, {2, 0}, {3, 2}, {4, 0}}));
}

TEST_F(NodeReplacerTest, TheReplacedNodeStaysInTheExpression) {
    sut.replace_node(e, 1, 4);
    EXPECT_TRUE(e.nodes.contains(1));
    EXPECT_EQ(e.roots, (std::vector<node_id>{0}));
}

TEST_F(NodeReplacerTest, AReplacementThatHoldsTheReplacedNodeKeepsItAsItsChild) {
    e.nodes.emplace(6, node{.content = node::call{.definition = not_definition, .children = {1}}});
    sut.replace_node(e, 1, 6);
    EXPECT_EQ(children_of(0), (std::vector<node_id>{6, 2}));
    EXPECT_EQ(children_of(6), (std::vector<node_id>{1}));
    EXPECT_EQ(parents.at(6), 0u);
}

TEST_F(NodeReplacerTest, AParentSlotIsFoundWithoutSearchingTheOtherNodes) {
    // A stale call elsewhere also lists node 3: the stored parent alone decides the slot.
    e.nodes.emplace(7, node{.content = node::call{.definition = not_definition, .children = {3}}});
    sut.replace_node(e, 3, 4);
    EXPECT_EQ(children_of(2), (std::vector<node_id>{4}));
    EXPECT_EQ(children_of(7), (std::vector<node_id>{3}));
}

TEST_F(NodeReplacerTest, AReplacementNotInTheExpressionThrowsInDebug) {
    EXPECT_THROW(sut.replace_node(e, 1, 9), std::logic_error);
}

TEST_F(NodeReplacerTest, AReplacedNodeWithNoParentThatIsNoRootThrowsInDebug) {
    EXPECT_THROW(sut.replace_node(e, 4, 5), std::logic_error);
}

TEST_F(NodeReplacerTest, AStoredParentThatDoesNotHoldTheReplacedNodeThrowsInDebug) {
    parents[4] = 2;
    EXPECT_THROW(sut.replace_node(e, 4, 5), std::logic_error);
}
