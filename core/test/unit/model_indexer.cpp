#include <memory>
#include <gmock/gmock.h>
#include <gtest/gtest.h>
#include "infrastructure/model_indexer.hpp"

namespace {

using ::testing::_;
using ::testing::InSequence;
using ::testing::IsNull;
using ::testing::NiceMock;
using ::testing::Ref;

struct MockSetCallers {
    MOCK_METHOD(void, set_callers, (const expression*, size_t, std::shared_ptr<const function_definition>));
};
struct MockIndexNode {
    MOCK_METHOD(void, index_node, (expression&, node_id));
};

// The model is not(x0) at nodes 4 = x0 and 7 = not(4); the indexer is a mock, so what the nodes are does not matter.
struct ModelIndexerTest : public ::testing::Test {
    NiceMock<MockSetCallers> set_callers;
    NiceMock<MockIndexNode> index_node;
    model_indexer<NiceMock<MockSetCallers>, NiceMock<MockIndexNode>> sut{set_callers, index_node};

    std::shared_ptr<const function_definition> not_definition = std::make_shared<const function_definition>(
        function_definition{.name = "not", .parameter_count = 1, .callable = {}, .expression = nullptr});
    expression model{.parameter_count = 1,
                     .roots = {7},
                     .nodes = {{4, node{.content = node::param{.index = 0}}},
                               {7, node{.content = node::call{.definition = not_definition, .children = {4}}}}}};
};

}

TEST_F(ModelIndexerTest, TheModelGetsOneCallerWithNoDefinitionThenEveryNodeIsIndexedInOrder) {
    InSequence order;
    EXPECT_CALL(set_callers, set_callers(&model, 1, IsNull()));
    EXPECT_CALL(index_node, index_node(Ref(model), 4));
    EXPECT_CALL(index_node, index_node(Ref(model), 7));
    sut.index_model(model);
}

TEST_F(ModelIndexerTest, AModelWithNoNodesIsOnlyGivenItsCaller) {
    model.nodes.clear();
    EXPECT_CALL(set_callers, set_callers(&model, 1, IsNull())).Times(1);
    EXPECT_CALL(index_node, index_node(_, _)).Times(0);
    sut.index_model(model);
}
