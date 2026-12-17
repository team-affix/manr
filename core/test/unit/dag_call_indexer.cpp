#include <memory>
#include <unordered_map>
#include <gmock/gmock.h>
#include <gtest/gtest.h>
#include "infrastructure/dag_call_indexer.hpp"

namespace {

using ::testing::_;
using ::testing::InSequence;
using ::testing::NiceMock;
using ::testing::Ref;

struct MockInsertCall {
    MOCK_METHOD(void, insert_call, (expression*, node_id));
};
struct MockGetCallers {
    MOCK_METHOD(size_t, get_callers, (const expression*), (const));
};
struct MockSetCallers {
    MOCK_METHOD(void, set_callers, (const expression*, size_t, std::shared_ptr<const function_definition>));
};
struct MockListExpression {
    MOCK_METHOD(void, list_expression, (expression&));
};

// The model over 1 = p0: 2 = h(1), a call of the helper h(x) = k(x), whose node 12 calls the helper k(x) = g(x), and
// 3 = g(1), a call of a primitive. Callers are what `callers` holds, which set_callers updates.
struct DagCallIndexerTest : public ::testing::Test {
    NiceMock<MockInsertCall> insert_call;
    NiceMock<MockGetCallers> get_callers;
    NiceMock<MockSetCallers> set_callers;
    NiceMock<MockListExpression> list_expression;
    dag_call_indexer<NiceMock<MockInsertCall>, NiceMock<MockGetCallers>, NiceMock<MockSetCallers>,
                     NiceMock<MockListExpression>>
        sut{insert_call, get_callers, set_callers, list_expression};
    std::shared_ptr<const function_definition> g = std::make_shared<const function_definition>(
        function_definition{.name = "g", .parameter_count = 1, .callable = {}, .expression = nullptr});
    std::shared_ptr<expression> k_body =
        std::make_shared<expression>(expression{.parameter_count = 1, .roots = {22}, .nodes = {}});
    std::shared_ptr<const function_definition> k = std::make_shared<const function_definition>(
        function_definition{.name = "k", .parameter_count = 1, .callable = {}, .expression = k_body});
    std::shared_ptr<expression> h_body =
        std::make_shared<expression>(expression{.parameter_count = 1, .roots = {12}, .nodes = {}});
    std::shared_ptr<const function_definition> h = std::make_shared<const function_definition>(
        function_definition{.name = "h", .parameter_count = 1, .callable = {}, .expression = h_body});
    expression model{.parameter_count = 1, .roots = {2}, .nodes = {}};
    std::unordered_map<const expression*, size_t> callers;

    void SetUp() override {
        k_body->nodes.emplace(21, node{.content = node::param{.index = 0}});
        k_body->nodes.emplace(22, node{.content = node::call{.definition = g, .children = {21}}});
        h_body->nodes.emplace(11, node{.content = node::param{.index = 0}});
        h_body->nodes.emplace(12, node{.content = node::call{.definition = k, .children = {11}}});
        model.nodes.emplace(1, node{.content = node::param{.index = 0}});
        model.nodes.emplace(2, node{.content = node::call{.definition = h, .children = {1}}});
        model.nodes.emplace(3, node{.content = node::call{.definition = g, .children = {1}}});
        ON_CALL(get_callers, get_callers(_)).WillByDefault([this](const expression* e) { return callers[e]; });
        ON_CALL(set_callers, set_callers(_, _, _))
            .WillByDefault([this](const expression* e, size_t count, std::shared_ptr<const function_definition>) {
                callers[e] = count;
            });
    }
};

}

TEST_F(DagCallIndexerTest, AParamOrACallOfAPrimitiveIsNoCall) {
    EXPECT_CALL(insert_call, insert_call(_, _)).Times(0);
    EXPECT_CALL(set_callers, set_callers(_, _, _)).Times(0);
    sut.index_call(model, 1);
    sut.index_call(model, 3);
}

TEST_F(DagCallIndexerTest, TheFirstCallOfAHelperListsItAndIndexesTheCallsInItInTurn) {
    InSequence ordered;
    EXPECT_CALL(insert_call, insert_call(&model, 2));
    EXPECT_CALL(set_callers, set_callers(h_body.get(), 1, h));
    EXPECT_CALL(list_expression, list_expression(Ref(*h_body)));
    EXPECT_CALL(insert_call, insert_call(h_body.get(), 12));
    EXPECT_CALL(set_callers, set_callers(k_body.get(), 1, k));
    EXPECT_CALL(list_expression, list_expression(Ref(*k_body)));
    sut.index_call(model, 2);
}

TEST_F(DagCallIndexerTest, AnotherCallOfAListedHelperOnlyCountsAsOneMoreCaller) {
    callers[h_body.get()] = 1;
    EXPECT_CALL(insert_call, insert_call(&model, 2));
    EXPECT_CALL(set_callers, set_callers(h_body.get(), 2, h));
    EXPECT_CALL(list_expression, list_expression(_)).Times(0);
    EXPECT_CALL(insert_call, insert_call(h_body.get(), _)).Times(0);
    sut.index_call(model, 2);
}
