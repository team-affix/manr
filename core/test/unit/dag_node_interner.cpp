#include <memory>
#include <optional>
#include <utility>
#include <gmock/gmock.h>
#include <gtest/gtest.h>
#include "infrastructure/dag_node_interner.hpp"

namespace {

using ::testing::_;
using ::testing::InSequence;
using ::testing::NiceMock;
using ::testing::Return;

struct MockFindNode {
    MOCK_METHOD(std::optional<node_id>, find_node, (const expression*, const node&), (const));
};
struct MockMakeId {
    MOCK_METHOD(node_id, make_id, ());
};
struct MockInsertContent {
    MOCK_METHOD(void, insert_content, (const expression*, const node&, node_id));
};
struct MockInsertNode {
    MOCK_METHOD(void, insert_node, (expression*, node_id));
};
struct MockInsertUsage {
    MOCK_METHOD(void, insert_usage, (node_id, dag_usage));
};
struct MockIndexCall {
    MOCK_METHOD(void, index_call, (expression&, node_id));
};

// The content f(1, 1) in an expression; by default no node has it and the next ID is 9.
struct DagNodeInternerTest : public ::testing::Test {
    NiceMock<MockFindNode> find_node;
    NiceMock<MockMakeId> make_id;
    NiceMock<MockInsertContent> insert_content;
    NiceMock<MockInsertNode> insert_node;
    NiceMock<MockInsertUsage> insert_usage;
    NiceMock<MockIndexCall> index_call;
    dag_node_interner<NiceMock<MockFindNode>, NiceMock<MockMakeId>, NiceMock<MockInsertContent>,
                      NiceMock<MockInsertNode>, NiceMock<MockInsertUsage>, NiceMock<MockIndexCall>>
        sut{find_node, make_id, insert_content, insert_node, insert_usage, index_call};
    std::shared_ptr<const function_definition> f = std::make_shared<const function_definition>(
        function_definition{.name = "f", .parameter_count = 2, .callable = {}, .expression = nullptr});
    expression into{.parameter_count = 1, .roots = {}, .nodes = {}};
    node content{.content = node::call{.definition = f, .children = {1, 1}}};

    void SetUp() override {
        ON_CALL(find_node, find_node(_, _)).WillByDefault(Return(std::nullopt));
        ON_CALL(make_id, make_id()).WillByDefault(Return(9));
    }
};

}

TEST_F(DagNodeInternerTest, AnExistingContentGivesItsNodeAndMakesNothing) {
    EXPECT_CALL(find_node, find_node(&into, content)).WillOnce(Return(std::optional<node_id>(4)));
    EXPECT_CALL(make_id, make_id()).Times(0);
    EXPECT_CALL(insert_node, insert_node(_, _)).Times(0);
    EXPECT_CALL(insert_usage, insert_usage(_, _)).Times(0);
    EXPECT_CALL(index_call, index_call(_, _)).Times(0);
    EXPECT_EQ(sut.intern_node(into, content), std::make_pair(node_id{4}, false));
    EXPECT_TRUE(into.nodes.empty());
}

TEST_F(DagNodeInternerTest, ANewContentIsANewNodeListedWithItAUsageOfEachChildPerSlotAndThenItsCallIndexed) {
    InSequence ordered;
    EXPECT_CALL(insert_content, insert_content(&into, content, 9));
    EXPECT_CALL(insert_node, insert_node(&into, 9));
    EXPECT_CALL(insert_usage, insert_usage(1, dag_usage{.parent = 9, .slot = 0}));
    EXPECT_CALL(insert_usage, insert_usage(1, dag_usage{.parent = 9, .slot = 1}));
    EXPECT_CALL(index_call, index_call(::testing::Ref(into), 9));
    EXPECT_EQ(sut.intern_node(into, content), std::make_pair(node_id{9}, true));
    EXPECT_EQ(into.nodes.at(9), content);
}

TEST_F(DagNodeInternerTest, ANewParamUsesNothing) {
    EXPECT_CALL(insert_usage, insert_usage(_, _)).Times(0);
    EXPECT_EQ(sut.intern_node(into, node{.content = node::param{.index = 0}}), std::make_pair(node_id{9}, true));
}
