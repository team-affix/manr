#include <map>
#include <memory>
#include <utility>
#include <vector>
#include <gmock/gmock.h>
#include <gtest/gtest.h>
#include "infrastructure/dag_body_interner.hpp"

namespace {

using ::testing::_;
using ::testing::NiceMock;

struct MockInternNode {
    MOCK_METHOD((std::pair<node_id, bool>), intern_node, (expression&, const node&));
};

// Interning gives the node already holding a content, else a new one from 20 up, as a store would. The expression
// interned into already holds 1 = p0 and 2 = g(1); `f` takes two bits.
struct DagBodyInternerTest : public ::testing::Test {
    NiceMock<MockInternNode> intern_node;
    dag_body_interner<NiceMock<MockInternNode>> sut{intern_node};
    std::shared_ptr<const function_definition> f = std::make_shared<const function_definition>(
        function_definition{.name = "f", .parameter_count = 2, .callable = {}, .expression = nullptr});
    std::shared_ptr<const function_definition> g = std::make_shared<const function_definition>(
        function_definition{.name = "g", .parameter_count = 1, .callable = {}, .expression = nullptr});
    expression into{.parameter_count = 1, .roots = {}, .nodes = {}};
    std::map<node, node_id> held;
    node_id next_id = 20;

    void SetUp() override {
        held = {{node{.content = node::param{.index = 0}}, 1},
                {node{.content = node::call{.definition = g, .children = {1}}}, 2}};
        ON_CALL(intern_node, intern_node(_, _)).WillByDefault([this](expression&, const node& content) {
            const auto found = held.find(content);
            if (found != held.end()) return std::make_pair(found->second, false);
            held.emplace(content, next_id);
            return std::make_pair(next_id++, true);
        });
    }
};

}

// body(a, b) = f(g(a), f(b, b)) with b's two reads two nodes, interned with a as p0 and b as g(p0).
TEST_F(DagBodyInternerTest, ParamsBecomeTheirArgumentsAndOnlyNewContentsAreCreated) {
    expression body{.parameter_count = 2, .roots = {6}, .nodes = {}};
    body.nodes.emplace(1, node{.content = node::param{.index = 0}});
    body.nodes.emplace(2, node{.content = node::call{.definition = g, .children = {1}}});
    body.nodes.emplace(3, node{.content = node::param{.index = 1}});
    body.nodes.emplace(4, node{.content = node::param{.index = 1}});
    body.nodes.emplace(5, node{.content = node::call{.definition = f, .children = {3, 4}}});
    body.nodes.emplace(6, node{.content = node::call{.definition = f, .children = {2, 5}}});
    const dag_interned_body interned =
        sut.intern_body(body, into, {node{.content = node::param{.index = 0}},
                                     node{.content = node::call{.definition = g, .children = {1}}}});
    EXPECT_EQ(interned.root, 21u);
    EXPECT_EQ(interned.created, (std::vector<std::pair<node_id, node_id>>{{5, 20}, {6, 21}}));
    EXPECT_EQ(held.at(node{.content = node::call{.definition = f, .children = {2, 2}}}), 20u);
    EXPECT_EQ(held.at(node{.content = node::call{.definition = f, .children = {2, 20}}}), 21u);
}

TEST_F(DagBodyInternerTest, ABodyNodeReachedTwiceIsInternedOnce) {
    expression body{.parameter_count = 1, .roots = {3}, .nodes = {}};
    body.nodes.emplace(1, node{.content = node::param{.index = 0}});
    body.nodes.emplace(2, node{.content = node::call{.definition = g, .children = {1}}});
    body.nodes.emplace(3, node{.content = node::call{.definition = f, .children = {2, 2}}});
    EXPECT_CALL(intern_node, intern_node(_, _)).Times(3);
    sut.intern_body(body, into, {node{.content = node::param{.index = 0}}});
}

TEST_F(DagBodyInternerTest, ABodyThatIsOneParamIsItsArgument) {
    expression body{.parameter_count = 1, .roots = {1}, .nodes = {}};
    body.nodes.emplace(1, node{.content = node::param{.index = 0}});
    const dag_interned_body interned =
        sut.intern_body(body, into, {node{.content = node::call{.definition = g, .children = {1}}}});
    EXPECT_EQ(interned, (dag_interned_body{.root = 2, .created = {}}));
}
