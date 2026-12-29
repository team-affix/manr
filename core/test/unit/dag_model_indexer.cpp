#include <memory>
#include <utility>
#include <vector>
#include <gmock/gmock.h>
#include <gtest/gtest.h>
#include "infrastructure/dag_model_indexer.hpp"

namespace {

using ::testing::_;
using ::testing::InSequence;
using ::testing::NiceMock;
using ::testing::Ref;
using ::testing::Return;

struct MockSetCallers {
    MOCK_METHOD(void, set_callers, (const expression*, size_t, std::shared_ptr<const function_definition>));
};
struct MockListExpression {
    MOCK_METHOD(void, list_expression, (expression&));
};
struct MockIndexCall {
    MOCK_METHOD(void, index_call, (expression&, node_id));
};
struct MockSetKeyed {
    MOCK_METHOD(void, set_keyed, (const expression*));
};
struct MockListEvaluations {
    MOCK_METHOD((std::vector<std::pair<evaluation*, record*>>), list_evaluations, (const expression*), (const));
};
struct MockPickEvaluations {
    MOCK_METHOD(std::vector<evaluation*>, pick_evaluations,
                ((const std::vector<std::pair<evaluation*, record*>>&)), (const));
};
struct MockIndexColumns {
    MOCK_METHOD(void, index_columns,
                (const expression&, const std::vector<node_id>&, const std::vector<evaluation*>&));
};

// A model over 1 = p0 with 2 = g(1), evaluated twice.
struct DagModelIndexerTest : public ::testing::Test {
    NiceMock<MockSetCallers> set_callers;
    NiceMock<MockListExpression> list_expression;
    NiceMock<MockIndexCall> index_call;
    NiceMock<MockSetKeyed> set_keyed;
    NiceMock<MockListEvaluations> list_evaluations;
    NiceMock<MockPickEvaluations> pick_evaluations;
    NiceMock<MockIndexColumns> index_columns;
    dag_model_indexer<NiceMock<MockSetCallers>, NiceMock<MockListExpression>, NiceMock<MockIndexCall>,
                      NiceMock<MockSetKeyed>, NiceMock<MockListEvaluations>, NiceMock<MockPickEvaluations>,
                      NiceMock<MockIndexColumns>>
        sut{set_callers, list_expression, index_call, set_keyed, list_evaluations, pick_evaluations, index_columns};
    std::shared_ptr<const function_definition> g = std::make_shared<const function_definition>(
        function_definition{.name = "g", .parameter_count = 1, .callable = {}, .expression = nullptr});
    expression model{.parameter_count = 1, .roots = {2}, .nodes = {}};
    evaluation first{.expression = nullptr, .arguments = {}, .records = {}, .owners = {}};
    evaluation second{.expression = nullptr, .arguments = {}, .records = {}, .owners = {}};
    record root{.outputs = {}, .steps = 0, .evaluations = {}};

    void SetUp() override {
        model.nodes.emplace(1, node{.content = node::param{.index = 0}});
        model.nodes.emplace(2, node{.content = node::call{.definition = g, .children = {1}}});
        ON_CALL(list_evaluations, list_evaluations(_))
            .WillByDefault(Return(std::vector<std::pair<evaluation*, record*>>{{&first, &root}, {&second, &root}}));
    }
};

}

TEST_F(DagModelIndexerTest, TheModelHasOneCallerAndNoDefinitionThenIsListedThenItsCallsIndexed) {
    InSequence ordered;
    EXPECT_CALL(set_callers, set_callers(&model, 1, std::shared_ptr<const function_definition>()));
    EXPECT_CALL(list_expression, list_expression(Ref(model)));
    EXPECT_CALL(index_call, index_call(Ref(model), 1));
    EXPECT_CALL(index_call, index_call(Ref(model), 2));
    sut.index_model(model);
}

TEST_F(DagModelIndexerTest, TheModelIsKeyedThenEveryNodeKeyedByItsBitsOverItsEvaluations) {
    InSequence ordered;
    EXPECT_CALL(index_call, index_call(_, _)).Times(2);
    EXPECT_CALL(set_keyed, set_keyed(&model));
    EXPECT_CALL(list_evaluations, list_evaluations(&model))
        .WillOnce(Return(std::vector<std::pair<evaluation*, record*>>{{&first, &root}, {&second, &root}}));
    EXPECT_CALL(pick_evaluations,
                pick_evaluations(std::vector<std::pair<evaluation*, record*>>{{&first, &root}, {&second, &root}}))
        .WillOnce(Return(std::vector<evaluation*>{&first, &second}));
    EXPECT_CALL(index_columns,
                index_columns(Ref(model), std::vector<node_id>{1, 2}, std::vector<evaluation*>{&first, &second}));
    sut.index_model(model);
}
