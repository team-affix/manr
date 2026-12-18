#include <memory>
#include <gmock/gmock.h>
#include <gtest/gtest.h>
#include "infrastructure/dag_node_writer.hpp"

namespace {

using ::testing::_;
using ::testing::InSequence;
using ::testing::NiceMock;
using ::testing::Return;

struct MockMakeId {
    MOCK_METHOD(node_id, make_id, ());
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

// The content f(1, 1) in an expression; the next ID is 9.
struct DagNodeWriterTest : public ::testing::Test {
    NiceMock<MockMakeId> make_id;
    NiceMock<MockInsertNode> insert_node;
    NiceMock<MockInsertUsage> insert_usage;
    NiceMock<MockIndexCall> index_call;
    dag_node_writer<NiceMock<MockMakeId>, NiceMock<MockInsertNode>, NiceMock<MockInsertUsage>,
                    NiceMock<MockIndexCall>>
        sut{make_id, insert_node, insert_usage, index_call};
    std::shared_ptr<const function_definition> f = std::make_shared<const function_definition>(
        function_definition{.name = "f", .parameter_count = 2, .callable = {}, .expression = nullptr});
    expression into{.parameter_count = 1, .roots = {}, .nodes = {}};
    node content{.content = node::call{.definition = f, .children = {1, 1}}};

    void SetUp() override {
        ON_CALL(make_id, make_id()).WillByDefault(Return(9));
    }
};

}

TEST_F(DagNodeWriterTest, ANodeIsNewListedWithAUsageOfEachChildPerSlotAndThenItsCallIndexed) {
    InSequence ordered;
    EXPECT_CALL(insert_node, insert_node(&into, 9));
    EXPECT_CALL(insert_usage, insert_usage(1, dag_usage{.parent = 9, .slot = 0}));
    EXPECT_CALL(insert_usage, insert_usage(1, dag_usage{.parent = 9, .slot = 1}));
    EXPECT_CALL(index_call, index_call(::testing::Ref(into), 9));
    EXPECT_EQ(sut.write_node(into, content), node_id{9});
    EXPECT_EQ(into.nodes.at(9), content);
}

TEST_F(DagNodeWriterTest, AContentAnotherNodeHasIsStillANewNode) {
    into.nodes.emplace(4, content);
    EXPECT_CALL(make_id, make_id()).WillOnce(Return(9));
    EXPECT_EQ(sut.write_node(into, content), node_id{9});
    EXPECT_EQ(into.nodes.size(), 2u);
}

TEST_F(DagNodeWriterTest, ANewParamUsesNothing) {
    EXPECT_CALL(insert_usage, insert_usage(_, _)).Times(0);
    EXPECT_EQ(sut.write_node(into, node{.content = node::param{.index = 0}}), node_id{9});
}
