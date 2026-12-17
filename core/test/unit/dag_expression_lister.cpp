#include <memory>
#include <optional>
#include <gmock/gmock.h>
#include <gtest/gtest.h>
#include "infrastructure/dag_expression_lister.hpp"

namespace {

using ::testing::InSequence;
using ::testing::StrictMock;

struct MockInsertContent {
    MOCK_METHOD(void, insert_content, (const expression*, const node&, node_id));
};
struct MockInsertNode {
    MOCK_METHOD(void, insert_node, (expression*, node_id));
};
struct MockInsertUsage {
    MOCK_METHOD(void, insert_usage, (node_id, dag_usage));
};

// A model of one bit with two roots: 2 = f(1, 1) over 1 = p0, and 1 itself.
struct DagExpressionListerTest : public ::testing::Test {
    StrictMock<MockInsertContent> insert_content;
    StrictMock<MockInsertNode> insert_node;
    StrictMock<MockInsertUsage> insert_usage;
    dag_expression_lister<StrictMock<MockInsertContent>, StrictMock<MockInsertNode>, StrictMock<MockInsertUsage>> sut{
        insert_content, insert_node, insert_usage};
    std::shared_ptr<const function_definition> f = std::make_shared<const function_definition>(
        function_definition{.name = "f", .parameter_count = 2, .callable = {}, .expression = nullptr});
    expression model{.parameter_count = 1, .roots = {2, 1}, .nodes = {}};

    void SetUp() override {
        model.nodes.emplace(1, node{.content = node::param{.index = 0}});
        model.nodes.emplace(2, node{.content = node::call{.definition = f, .children = {1, 1}}});
    }
};

}

TEST_F(DagExpressionListerTest, EveryNodeIsListedWithItsContentThenEveryChildSlotAndRootSlotIsAUsage) {
    InSequence ordered;
    EXPECT_CALL(insert_content, insert_content(&model, model.nodes.at(1), 1));
    EXPECT_CALL(insert_node, insert_node(&model, 1));
    EXPECT_CALL(insert_content, insert_content(&model, model.nodes.at(2), 2));
    EXPECT_CALL(insert_node, insert_node(&model, 2));
    EXPECT_CALL(insert_usage, insert_usage(1, dag_usage{.parent = 2, .slot = 0}));
    EXPECT_CALL(insert_usage, insert_usage(1, dag_usage{.parent = 2, .slot = 1}));
    EXPECT_CALL(insert_usage, insert_usage(2, dag_usage{.parent = std::nullopt, .slot = 0}));
    EXPECT_CALL(insert_usage, insert_usage(1, dag_usage{.parent = std::nullopt, .slot = 1}));
    sut.list_expression(model);
}
