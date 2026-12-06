#include <memory>
#include <vector>
#include <gmock/gmock.h>
#include <gtest/gtest.h>
#include "infrastructure/cut_syntax_replacer.hpp"

namespace {

using ::testing::Return;

struct MockMakeNodeId {
    MOCK_METHOD(node_id, make_node_id, ());
};

// A body f(g(p0, h()), p1) over nodes: 1 = p0, 2 = h(), 3 = g(1, 2), 4 = p1, 5 = f(3, 4). New IDs start at 100.
struct CutSyntaxReplacerTest : public ::testing::Test {
    ::testing::NiceMock<MockMakeNodeId> make_node_id;
    cut_syntax_replacer<::testing::NiceMock<MockMakeNodeId>> sut{make_node_id};
    std::shared_ptr<const function_definition> named = make_definition("f");
    std::shared_ptr<const function_definition> candidate = make_definition("candidate");
    body syntax{{nullptr, nullptr}};
    node_id next_id = 100;

    std::shared_ptr<const function_definition> make_definition(const char* name) const {
        return std::make_shared<const function_definition>(
            function_definition{.name = name, .function_type = nullptr, .callable = {}});
    }
    void SetUp() override {
        syntax.insert_node(1, node{.content = node::param{.index = 0}});
        syntax.insert_node(2, node{.content = node::call{.definition = named, .children = {}}});
        syntax.insert_node(3, node{.content = node::call{.definition = named, .children = {1, 2}}});
        syntax.insert_node(4, node{.content = node::param{.index = 1}});
        syntax.insert_node(5, node{.content = node::call{.definition = named, .children = {3, 4}}});
        syntax.set_root(5);
        ON_CALL(make_node_id, make_node_id()).WillByDefault([this]() { return next_id++; });
    }
    const node::call& call_at(node_id id) const { return std::get<node::call>(syntax.get_node(id).content); }
};

}

TEST_F(CutSyntaxReplacerTest, ACallToTheDefinitionOverTheEdgesTakesTheCutRootsSlot) {
    const cut replaced{.body = &syntax, .root = 3, .frontier = {1, 2}};
    const cut_region region{.interior = {3}, .edges = {1, 2}, .reads_arguments = false};
    const planted_call planted = sut.replace_syntax(replaced, region, candidate);
    EXPECT_EQ(planted, (planted_call{.call_node = 100, .param_nodes = {}}));
    EXPECT_EQ(call_at(100).definition, candidate);
    EXPECT_EQ(call_at(100).children, (std::vector<node_id>{1, 2}));
    EXPECT_EQ(call_at(5).children, (std::vector<node_id>{100, 4}));
    EXPECT_FALSE(syntax.get_nodes().contains(3));
    EXPECT_EQ(syntax.get_nodes().size(), 5u);
}

TEST_F(CutSyntaxReplacerTest, ACutThatReadsArgumentsGetsANewParamNodePerParameterAfterTheEdges) {
    const cut replaced{.body = &syntax, .root = 3, .frontier = {1}};
    const cut_region region{.interior = {3, 2}, .edges = {1}, .reads_arguments = true};
    const planted_call planted = sut.replace_syntax(replaced, region, candidate);
    EXPECT_EQ(planted, (planted_call{.call_node = 100, .param_nodes = {101, 102}}));
    EXPECT_EQ(call_at(100).children, (std::vector<node_id>{1, 101, 102}));
    EXPECT_EQ(syntax.get_node(101), (node{.content = node::param{.index = 0}}));
    EXPECT_EQ(syntax.get_node(102), (node{.content = node::param{.index = 1}}));
    EXPECT_FALSE(syntax.get_nodes().contains(2));
    EXPECT_FALSE(syntax.get_nodes().contains(3));
}

TEST_F(CutSyntaxReplacerTest, ReplacingAtTheBodysRootMakesTheCallTheRoot) {
    const cut replaced{.body = &syntax, .root = 5, .frontier = {3}};
    const cut_region region{.interior = {5, 4}, .edges = {3}, .reads_arguments = true};
    sut.replace_syntax(replaced, region, candidate);
    EXPECT_EQ(syntax.get_root(), 100u);
    EXPECT_EQ(call_at(100).children, (std::vector<node_id>{3, 101, 102}));
    EXPECT_EQ(syntax.get_nodes().size(), 6u);
}

TEST_F(CutSyntaxReplacerTest, TheEdgesBelongToTheCallAfterwards) {
    const cut replaced{.body = &syntax, .root = 3, .frontier = {1, 2}};
    const cut_region region{.interior = {3}, .edges = {1, 2}, .reads_arguments = false};
    sut.replace_syntax(replaced, region, candidate);
    syntax.insert_node(50, node{.content = node::param{.index = 1}});
    syntax.replace_node(1, 50);
    EXPECT_EQ(call_at(100).children, (std::vector<node_id>{50, 2}));
}

TEST_F(CutSyntaxReplacerTest, TheErasedInteriorNoLongerKeepsItsDefinitionsAlive) {
    const std::weak_ptr<const function_definition> watched = named;
    named.reset();
    const cut replaced{.body = &syntax, .root = 5, .frontier = {}};
    const cut_region region{.interior = {5, 3, 1, 2, 4}, .edges = {}, .reads_arguments = true};
    sut.replace_syntax(replaced, region, candidate);
    EXPECT_TRUE(watched.expired());
    EXPECT_EQ(syntax.get_nodes().size(), 3u);
}
