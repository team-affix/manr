#include <cstddef>
#include <map>
#include <memory>
#include <gmock/gmock.h>
#include <gtest/gtest.h>
#include "infrastructure/node_unindexer.hpp"

namespace {

using ::testing::_;
using ::testing::AnyNumber;
using ::testing::InSequence;
using ::testing::NiceMock;

using definition_t = std::shared_ptr<const function_definition>;

struct MockGetCallers {
    MOCK_METHOD(size_t, get_callers, (const expression*), (const));
};
struct MockSetCallers {
    MOCK_METHOD(void, set_callers, (const expression*, size_t, definition_t));
};
struct MockEraseNode {
    MOCK_METHOD(void, erase_node, (node_id));
};
struct MockEraseCall {
    MOCK_METHOD(void, erase_call, (node_id));
};
struct MockEraseParent {
    MOCK_METHOD(void, erase_parent, (node_id));
};

// The model is h(not(x0)) at nodes 1 = x0, 2 = not(1), 3 = h(2); the helper h is g(not(y)) at 10 = y, 11 = not(10),
// 12 = g(11); the helper g is the identity at 20. `not` is a primitive. How many callers each expression has is
// played by `callers`, which set_callers writes: the model and both helpers have one, by default.
struct NodeUnindexerTest : public ::testing::Test {
    NiceMock<MockGetCallers> get_callers;
    NiceMock<MockSetCallers> set_callers;
    NiceMock<MockEraseNode> erase_node;
    NiceMock<MockEraseCall> erase_call;
    NiceMock<MockEraseParent> erase_parent;
    node_unindexer<NiceMock<MockGetCallers>, NiceMock<MockSetCallers>, NiceMock<MockEraseNode>,
                   NiceMock<MockEraseCall>, NiceMock<MockEraseParent>>
        sut{get_callers, set_callers, erase_node, erase_call, erase_parent};

    definition_t not_definition = std::make_shared<const function_definition>(
        function_definition{.name = "not", .parameter_count = 1, .callable = {}, .expression = nullptr});
    std::shared_ptr<expression> g_expression = std::make_shared<expression>(
        expression{.parameter_count = 1, .roots = {20}, .nodes = {{20, node{.content = node::param{.index = 0}}}}});
    definition_t g = std::make_shared<const function_definition>(
        function_definition{.name = "g", .parameter_count = 1, .callable = {}, .expression = g_expression});
    std::shared_ptr<expression> h_expression = std::make_shared<expression>(expression{
        .parameter_count = 1,
        .roots = {12},
        .nodes = {{10, node{.content = node::param{.index = 0}}},
                  {11, node{.content = node::call{.definition = not_definition, .children = {10}}}},
                  {12, node{.content = node::call{.definition = g, .children = {11}}}}}});
    definition_t h = std::make_shared<const function_definition>(
        function_definition{.name = "h", .parameter_count = 1, .callable = {}, .expression = h_expression});
    expression model{.parameter_count = 1,
                     .roots = {3},
                     .nodes = {{1, node{.content = node::param{.index = 0}}},
                               {2, node{.content = node::call{.definition = not_definition, .children = {1}}}},
                               {3, node{.content = node::call{.definition = h, .children = {2}}}}}};
    std::map<const expression*, size_t> callers{{&model, 1}, {h_expression.get(), 1}, {g_expression.get(), 1}};

    void SetUp() override {
        ON_CALL(get_callers, get_callers(_)).WillByDefault([this](const expression* e) {
            return callers.contains(e) ? callers.at(e) : 0;
        });
        ON_CALL(set_callers, set_callers(_, _, _)).WillByDefault([this](const expression* e, size_t count, definition_t) {
            callers[e] = count;
        });
    }
};

}

TEST_F(NodeUnindexerTest, ANodeOfAnExpressionWithNoCallersWasNeverListed) {
    callers.erase(&model);
    EXPECT_CALL(erase_node, erase_node(_)).Times(0);
    EXPECT_CALL(erase_call, erase_call(_)).Times(0);
    EXPECT_CALL(set_callers, set_callers(_, _, _)).Times(0);
    EXPECT_CALL(erase_parent, erase_parent(_)).Times(0);
    sut.unindex_node(model, 3);
}

TEST_F(NodeUnindexerTest, AParamIsUnlistedAsANodeAlone) {
    EXPECT_CALL(erase_node, erase_node(1)).Times(1);
    EXPECT_CALL(erase_call, erase_call(_)).Times(0);
    EXPECT_CALL(set_callers, set_callers(_, _, _)).Times(0);
    sut.unindex_node(model, 1);
}

TEST_F(NodeUnindexerTest, ACallOfAPrimitiveIsUnlistedAsANodeAlone) {
    EXPECT_CALL(erase_node, erase_node(2)).Times(1);
    EXPECT_CALL(erase_call, erase_call(_)).Times(0);
    EXPECT_CALL(set_callers, set_callers(_, _, _)).Times(0);
    sut.unindex_node(model, 2);
}

TEST_F(NodeUnindexerTest, ACallOfAHelperCalledElsewhereGivesItOneCallerFewerThenUnlistsTheCallAndTheNode) {
    callers[h_expression.get()] = 2;
    InSequence order;
    EXPECT_CALL(set_callers, set_callers(h_expression.get(), 1, h));
    EXPECT_CALL(erase_call, erase_call(3));
    EXPECT_CALL(erase_parent, erase_parent(3));
    EXPECT_CALL(erase_node, erase_node(3));
    sut.unindex_node(model, 3);
    EXPECT_EQ(callers.at(h_expression.get()), 1u);
}

TEST_F(NodeUnindexerTest, AHelperCalledElsewhereKeepsItsNodesListed) {
    callers[h_expression.get()] = 2;
    EXPECT_CALL(erase_node, erase_node(_)).Times(0);
    EXPECT_CALL(erase_node, erase_node(3)).Times(1);
    EXPECT_CALL(erase_call, erase_call(_)).Times(0);
    EXPECT_CALL(erase_call, erase_call(3)).Times(1);
    sut.unindex_node(model, 3);
}

TEST_F(NodeUnindexerTest, AHelpersLastCallerUnlistsEveryNodeOfItAndOfTheHelpersOnlyItReachedFirst) {
    InSequence order;
    EXPECT_CALL(erase_parent, erase_parent(10));
    EXPECT_CALL(erase_node, erase_node(10));
    EXPECT_CALL(erase_parent, erase_parent(11));
    EXPECT_CALL(erase_node, erase_node(11));
    EXPECT_CALL(erase_parent, erase_parent(20));
    EXPECT_CALL(erase_node, erase_node(20));
    EXPECT_CALL(set_callers, set_callers(g_expression.get(), 0, g));
    EXPECT_CALL(erase_call, erase_call(12));
    EXPECT_CALL(erase_parent, erase_parent(12));
    EXPECT_CALL(erase_node, erase_node(12));
    EXPECT_CALL(set_callers, set_callers(h_expression.get(), 0, h));
    EXPECT_CALL(erase_call, erase_call(3));
    EXPECT_CALL(erase_parent, erase_parent(3));
    EXPECT_CALL(erase_node, erase_node(3));
    sut.unindex_node(model, 3);
    EXPECT_EQ(callers.at(h_expression.get()), 0u);
    EXPECT_EQ(callers.at(g_expression.get()), 0u);
}

TEST_F(NodeUnindexerTest, AHelperReachedAlsoElsewhereKeepsItsNodesWhenItsCallerGoes) {
    callers[g_expression.get()] = 2;
    EXPECT_CALL(erase_node, erase_node(_)).Times(AnyNumber());
    EXPECT_CALL(erase_node, erase_node(20)).Times(0);
    EXPECT_CALL(set_callers, set_callers(_, _, _)).Times(AnyNumber());
    EXPECT_CALL(set_callers, set_callers(g_expression.get(), 1, g)).Times(1);
    sut.unindex_node(model, 3);
}

TEST_F(NodeUnindexerTest, ANodeOfAHelperWithCallersIsUnlistedFromTheHelper) {
    callers[g_expression.get()] = 2;
    InSequence order;
    EXPECT_CALL(set_callers, set_callers(g_expression.get(), 1, g));
    EXPECT_CALL(erase_call, erase_call(12));
    EXPECT_CALL(erase_node, erase_node(12));
    sut.unindex_node(*h_expression, 12);
}

TEST_F(NodeUnindexerTest, AParamsParentIsErasedBeforeTheNode) {
    InSequence order;
    EXPECT_CALL(erase_parent, erase_parent(1));
    EXPECT_CALL(erase_node, erase_node(1));
    sut.unindex_node(model, 1);
}

TEST_F(NodeUnindexerTest, ACallOfAPrimitiveErasesItsOwnParentButNotItsChildrens) {
    EXPECT_CALL(erase_parent, erase_parent(_)).Times(0);
    EXPECT_CALL(erase_parent, erase_parent(2)).Times(1);
    sut.unindex_node(model, 2);
}

TEST_F(NodeUnindexerTest, AHelperCalledElsewhereKeepsTheParentsOfItsNodes) {
    callers[h_expression.get()] = 2;
    EXPECT_CALL(erase_parent, erase_parent(_)).Times(0);
    EXPECT_CALL(erase_parent, erase_parent(3)).Times(1);
    sut.unindex_node(model, 3);
}
