#include <memory>
#include <utility>
#include <vector>
#include <gmock/gmock.h>
#include <gtest/gtest.h>
#include "infrastructure/dag_body_writer.hpp"

namespace {

using ::testing::_;
using ::testing::NiceMock;

struct MockWriteNode {
    MOCK_METHOD(node_id, write_node, (expression&, const node&));
};

// Writing gives a new node from 20 up and keeps what it wrote; `f` takes two bits and `g` one.
struct DagBodyWriterTest : public ::testing::Test {
    NiceMock<MockWriteNode> write_node;
    dag_body_writer<NiceMock<MockWriteNode>> sut{write_node};
    std::shared_ptr<const function_definition> f = std::make_shared<const function_definition>(
        function_definition{.name = "f", .parameter_count = 2, .callable = {}, .expression = nullptr});
    std::shared_ptr<const function_definition> g = std::make_shared<const function_definition>(
        function_definition{.name = "g", .parameter_count = 1, .callable = {}, .expression = nullptr});
    expression into{.parameter_count = 1, .roots = {}, .nodes = {}};
    std::vector<node> wrote;

    void SetUp() override {
        ON_CALL(write_node, write_node(_, _)).WillByDefault([this](expression&, const node& content) {
            wrote.push_back(content);
            return node_id{20 + wrote.size() - 1};
        });
    }
};

}

// body(a, b) = f(g(a), f(b, b)) with b's two reads two nodes, written with a as a param of the expression and b as
// its existing node 7.
TEST_F(DagBodyWriterTest, AParamForANodeSharesItAndAParamOfTheExpressionIsMadeNew) {
    expression body{.parameter_count = 2, .roots = {6}, .nodes = {}};
    body.nodes.emplace(1, node{.content = node::param{.index = 0}});
    body.nodes.emplace(2, node{.content = node::call{.definition = g, .children = {1}}});
    body.nodes.emplace(3, node{.content = node::param{.index = 1}});
    body.nodes.emplace(4, node{.content = node::param{.index = 1}});
    body.nodes.emplace(5, node{.content = node::call{.definition = f, .children = {3, 4}}});
    body.nodes.emplace(6, node{.content = node::call{.definition = f, .children = {2, 5}}});
    const dag_written_body written = sut.write_body(
        body, into, {dag_input{.source = node::param{.index = 0}}, dag_input{.source = node_id{7}}});
    EXPECT_EQ(written.root, 23u);
    EXPECT_EQ(written.created, (std::vector<std::pair<node_id, node_id>>{{1, 20}, {2, 21}, {5, 22}, {6, 23}}));
    EXPECT_EQ(wrote, (std::vector<node>{node{.content = node::param{.index = 0}},
                                        node{.content = node::call{.definition = g, .children = {20}}},
                                        node{.content = node::call{.definition = f, .children = {7, 7}}},
                                        node{.content = node::call{.definition = f, .children = {21, 22}}}}));
}

TEST_F(DagBodyWriterTest, ABodyNodeReachedTwiceIsWrittenOnce) {
    expression body{.parameter_count = 1, .roots = {3}, .nodes = {}};
    body.nodes.emplace(1, node{.content = node::param{.index = 0}});
    body.nodes.emplace(2, node{.content = node::call{.definition = g, .children = {1}}});
    body.nodes.emplace(3, node{.content = node::call{.definition = f, .children = {2, 2}}});
    EXPECT_CALL(write_node, write_node(_, _)).Times(3);
    sut.write_body(body, into, {dag_input{.source = node::param{.index = 0}}});
}

TEST_F(DagBodyWriterTest, ABodyThatIsOneParamForANodeIsThatNodeAndMakesNothing) {
    expression body{.parameter_count = 1, .roots = {1}, .nodes = {}};
    body.nodes.emplace(1, node{.content = node::param{.index = 0}});
    EXPECT_CALL(write_node, write_node(_, _)).Times(0);
    const dag_written_body written = sut.write_body(body, into, {dag_input{.source = node_id{2}}});
    EXPECT_EQ(written, (dag_written_body{.root = 2, .created = {}}));
}
