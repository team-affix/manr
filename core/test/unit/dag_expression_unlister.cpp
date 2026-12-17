#include <memory>
#include <vector>
#include <gmock/gmock.h>
#include <gtest/gtest.h>
#include "infrastructure/dag_expression_unlister.hpp"

namespace {

using ::testing::_;
using ::testing::Expectation;
using ::testing::InSequence;
using ::testing::NiceMock;

struct MockEraseUsage {
    MOCK_METHOD(void, erase_usage, (node_id, dag_usage));
};
struct MockEraseNode {
    MOCK_METHOD(void, erase_node, (node_id));
};
struct MockEraseContent {
    MOCK_METHOD(void, erase_content, (const expression*, const node&));
};

// A helper over 1 = p0: 2 = g(1) and 3 = f(2, 2), its root.
struct DagExpressionUnlisterTest : public ::testing::Test {
    NiceMock<MockEraseUsage> erase_usage;
    NiceMock<MockEraseNode> erase_node;
    NiceMock<MockEraseContent> erase_content;
    dag_expression_unlister<NiceMock<MockEraseUsage>, NiceMock<MockEraseNode>, NiceMock<MockEraseContent>> sut{
        erase_usage, erase_node, erase_content};
    std::shared_ptr<const function_definition> f = std::make_shared<const function_definition>(
        function_definition{.name = "f", .parameter_count = 2, .callable = {}, .expression = nullptr});
    std::shared_ptr<const function_definition> g = std::make_shared<const function_definition>(
        function_definition{.name = "g", .parameter_count = 1, .callable = {}, .expression = nullptr});
    expression helper{.parameter_count = 1, .roots = {3}, .nodes = {}};

    void SetUp() override {
        helper.nodes.emplace(1, node{.content = node::param{.index = 0}});
        helper.nodes.emplace(2, node{.content = node::call{.definition = g, .children = {1}}});
        helper.nodes.emplace(3, node{.content = node::call{.definition = f, .children = {2, 2}}});
    }
};

}

TEST_F(DagExpressionUnlisterTest, EveryUsageGoesBeforeAnyNodeTheRootsFirst) {
    InSequence ordered;
    EXPECT_CALL(erase_usage, erase_usage(3, dag_usage{.parent = std::nullopt, .slot = 0}));
    EXPECT_CALL(erase_usage, erase_usage(1, dag_usage{.parent = 2, .slot = 0}));
    EXPECT_CALL(erase_usage, erase_usage(2, dag_usage{.parent = 3, .slot = 0}));
    EXPECT_CALL(erase_usage, erase_usage(2, dag_usage{.parent = 3, .slot = 1}));
    EXPECT_CALL(erase_node, erase_node(_)).Times(3);
    sut.unlist_expression(helper);
}

TEST_F(DagExpressionUnlisterTest, EachNodeGoesThenItsContent) {
    InSequence ordered;
    for (const node_id id : {1, 2, 3}) {
        EXPECT_CALL(erase_node, erase_node(id));
        EXPECT_CALL(erase_content, erase_content(&helper, helper.nodes.at(id)));
    }
    sut.unlist_expression(helper);
}

TEST_F(DagExpressionUnlisterTest, TheExpressionItselfIsLeftAsItWas) {
    sut.unlist_expression(helper);
    EXPECT_EQ(helper.nodes.size(), 3u);
    EXPECT_EQ(helper.roots, (std::vector<node_id>{3}));
}
