#include <cstddef>
#include <map>
#include <memory>
#include <gmock/gmock.h>
#include <gtest/gtest.h>
#include "infrastructure/node_indexer.hpp"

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
struct MockInsertNode {
    MOCK_METHOD(void, insert_node, (expression*, node_id));
};
struct MockSetParent {
    MOCK_METHOD(void, set_parent, (node_id, node_id));
};
struct MockInsertCall {
    MOCK_METHOD(void, insert_call, (expression*, node_id));
};

// The model is h(not(x0)) at nodes 1 = x0, 2 = not(1), 3 = h(2); the helper h is g(not(y)) at 10 = y, 11 = not(10),
// 12 = g(11); the helper g is the identity at 20. `not` is a primitive. How many callers each expression has is
// played by `callers`, which set_callers writes: the model has one, the helpers none, by default.
struct NodeIndexerTest : public ::testing::Test {
    NiceMock<MockGetCallers> get_callers;
    NiceMock<MockSetCallers> set_callers;
    NiceMock<MockInsertNode> insert_node;
    NiceMock<MockSetParent> set_parent;
    NiceMock<MockInsertCall> insert_call;
    node_indexer<NiceMock<MockGetCallers>, NiceMock<MockSetCallers>, NiceMock<MockInsertNode>,
                 NiceMock<MockSetParent>, NiceMock<MockInsertCall>>
        sut{get_callers, set_callers, insert_node, set_parent, insert_call};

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
    std::map<const expression*, size_t> callers{{&model, 1}};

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

TEST_F(NodeIndexerTest, ANodeOfAnExpressionWithNoCallersIsLeftOut) {
    callers.clear();
    EXPECT_CALL(insert_node, insert_node(_, _)).Times(0);
    EXPECT_CALL(insert_call, insert_call(_, _)).Times(0);
    EXPECT_CALL(set_callers, set_callers(_, _, _)).Times(0);
    EXPECT_CALL(set_parent, set_parent(_, _)).Times(0);
    sut.index_node(model, 3);
}

TEST_F(NodeIndexerTest, AParamIsListedAsANodeAlone) {
    EXPECT_CALL(insert_node, insert_node(&model, 1)).Times(1);
    EXPECT_CALL(insert_call, insert_call(_, _)).Times(0);
    EXPECT_CALL(set_callers, set_callers(_, _, _)).Times(0);
    EXPECT_CALL(set_parent, set_parent(_, _)).Times(0);
    sut.index_node(model, 1);
}

TEST_F(NodeIndexerTest, ACallOfAPrimitiveIsListedAsANodeAndNotAsACall) {
    EXPECT_CALL(insert_node, insert_node(&model, 2)).Times(1);
    EXPECT_CALL(set_parent, set_parent(1, 2)).Times(1);
    EXPECT_CALL(insert_call, insert_call(_, _)).Times(0);
    EXPECT_CALL(set_callers, set_callers(_, _, _)).Times(0);
    sut.index_node(model, 2);
}

TEST_F(NodeIndexerTest, ACallOfAHelperAlreadyCalledIsListedAndGivesItOneCallerMore) {
    callers[h_expression.get()] = 1;
    InSequence order;
    EXPECT_CALL(insert_node, insert_node(&model, 3));
    EXPECT_CALL(set_parent, set_parent(2, 3));
    EXPECT_CALL(insert_call, insert_call(&model, 3));
    EXPECT_CALL(set_callers, set_callers(h_expression.get(), 2, h));
    sut.index_node(model, 3);
    EXPECT_EQ(callers.at(h_expression.get()), 2u);
}

TEST_F(NodeIndexerTest, AHelperAlreadyCalledHasNoNodeListedAgain) {
    callers[h_expression.get()] = 1;
    EXPECT_CALL(insert_node, insert_node(_, _)).Times(0);
    EXPECT_CALL(insert_node, insert_node(&model, 3)).Times(1);
    sut.index_node(model, 3);
}

TEST_F(NodeIndexerTest, AHelpersFirstCallerListsEveryNodeOfItAndOfTheHelpersItReachesFirst) {
    InSequence order;
    EXPECT_CALL(insert_node, insert_node(&model, 3));
    EXPECT_CALL(set_parent, set_parent(2, 3));
    EXPECT_CALL(insert_call, insert_call(&model, 3));
    EXPECT_CALL(set_callers, set_callers(h_expression.get(), 1, h));
    EXPECT_CALL(insert_node, insert_node(h_expression.get(), 10));
    EXPECT_CALL(insert_node, insert_node(h_expression.get(), 11));
    EXPECT_CALL(set_parent, set_parent(10, 11));
    EXPECT_CALL(insert_node, insert_node(h_expression.get(), 12));
    EXPECT_CALL(set_parent, set_parent(11, 12));
    EXPECT_CALL(insert_call, insert_call(h_expression.get(), 12));
    EXPECT_CALL(set_callers, set_callers(g_expression.get(), 1, g));
    EXPECT_CALL(insert_node, insert_node(g_expression.get(), 20));
    sut.index_node(model, 3);
    EXPECT_EQ(callers.at(h_expression.get()), 1u);
    EXPECT_EQ(callers.at(g_expression.get()), 1u);
}

TEST_F(NodeIndexerTest, AHelperReachedFirstThroughAnotherAlreadyCalledIsNotListedAgain) {
    callers[g_expression.get()] = 1;
    EXPECT_CALL(insert_node, insert_node(_, _)).Times(AnyNumber());
    EXPECT_CALL(insert_node, insert_node(g_expression.get(), _)).Times(0);
    EXPECT_CALL(set_callers, set_callers(_, _, _)).Times(AnyNumber());
    EXPECT_CALL(set_callers, set_callers(g_expression.get(), 2, g)).Times(1);
    sut.index_node(model, 3);
}

TEST_F(NodeIndexerTest, ANodeOfAHelperWithCallersIsListedInTheHelper) {
    callers[h_expression.get()] = 1;
    callers[g_expression.get()] = 1;
    InSequence order;
    EXPECT_CALL(insert_node, insert_node(h_expression.get(), 12));
    EXPECT_CALL(set_parent, set_parent(11, 12));
    EXPECT_CALL(insert_call, insert_call(h_expression.get(), 12));
    EXPECT_CALL(set_callers, set_callers(g_expression.get(), 2, g));
    sut.index_node(*h_expression, 12);
}

TEST_F(NodeIndexerTest, ACallIsSetAsTheParentOfEachOfItsChildrenInOrder) {
    model.nodes.emplace(4, node{.content = node::param{.index = 0}});
    model.nodes.emplace(5, node{.content = node::call{.definition = not_definition, .children = {4, 1}}});
    InSequence order;
    EXPECT_CALL(insert_node, insert_node(&model, 5));
    EXPECT_CALL(set_parent, set_parent(4, 5));
    EXPECT_CALL(set_parent, set_parent(1, 5));
    sut.index_node(model, 5);
}

TEST_F(NodeIndexerTest, AHelperAlreadyCalledHasNoParentSetAgain) {
    callers[h_expression.get()] = 1;
    EXPECT_CALL(set_parent, set_parent(_, _)).Times(0);
    EXPECT_CALL(set_parent, set_parent(2, 3)).Times(1);
    sut.index_node(model, 3);
}
