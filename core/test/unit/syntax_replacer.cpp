#include <memory>
#include <variant>
#include <vector>
#include <gmock/gmock.h>
#include <gtest/gtest.h>
#include "infrastructure/syntax_replacer.hpp"

namespace {

using ::testing::_;
using ::testing::InSequence;
using ::testing::NiceMock;
using ::testing::Ref;

struct MockMakeId {
    MOCK_METHOD(node_id, make_id, ());
};
struct MockReplaceNode {
    MOCK_METHOD(void, replace_node, (expression&, node_id, node_id), (const));
};

// An expression f(g(p0, h()), p1) over nodes: 1 = p0, 2 = h(), 3 = g(1, 2), 4 = p1, 5 = f(3, 4). New IDs start at
// 100. The node replacer is a mock, so the parent's slot is not changed here.
struct SyntaxReplacerTest : public ::testing::Test {
    NiceMock<MockMakeId> make_id;
    NiceMock<MockReplaceNode> replace_node;
    syntax_replacer<NiceMock<MockMakeId>, NiceMock<MockReplaceNode>> sut{make_id, replace_node};
    std::shared_ptr<const function_definition> named = make_definition("f");
    std::shared_ptr<const function_definition> candidate = make_definition("candidate");
    expression replaced_expression{.parameter_types = {nullptr, nullptr}, .root = 5, .nodes = {}};
    node_id next_id = 100;

    static std::shared_ptr<const function_definition> make_definition(const char* name) {
        return std::make_shared<const function_definition>(
            function_definition{.name = name, .function_type = nullptr, .callable = {}, .expression = nullptr});
    }
    void SetUp() override {
        replaced_expression.nodes.emplace(1, node{.content = node::param{.index = 0}});
        replaced_expression.nodes.emplace(2, node{.content = node::call{.definition = named, .children = {}}});
        replaced_expression.nodes.emplace(3, node{.content = node::call{.definition = named, .children = {1, 2}}});
        replaced_expression.nodes.emplace(4, node{.content = node::param{.index = 1}});
        replaced_expression.nodes.emplace(5, node{.content = node::call{.definition = named, .children = {3, 4}}});
        ON_CALL(make_id, make_id()).WillByDefault([this]() { return next_id++; });
    }
    const node::call& call_at(node_id id) const {
        return std::get<node::call>(replaced_expression.nodes.at(id).content);
    }
};

}

TEST_F(SyntaxReplacerTest, ACallToTheDefinitionOverTheEdgesIsMadeForACutReadingNoArguments) {
    const cut replaced{.expression = &replaced_expression, .root = 3, .frontier = {1, 2}};
    const cut_region region{.interior = {3}, .edges = {1, 2}, .reads_arguments = false};
    EXPECT_EQ(sut.replace_syntax(replaced, region, candidate), (cut_call{.call_node = 100, .param_nodes = {}}));
    EXPECT_EQ(call_at(100).definition, candidate);
    EXPECT_EQ(call_at(100).children, (std::vector<node_id>{1, 2}));
}

TEST_F(SyntaxReplacerTest, TheCallTakesTheCutRootsSlot) {
    const cut replaced{.expression = &replaced_expression, .root = 3, .frontier = {1, 2}};
    const cut_region region{.interior = {3}, .edges = {1, 2}, .reads_arguments = false};
    EXPECT_CALL(replace_node, replace_node(Ref(replaced_expression), 3, 100));
    sut.replace_syntax(replaced, region, candidate);
}

TEST_F(SyntaxReplacerTest, TheInteriorIsErasedAndEverythingElseKept) {
    const cut replaced{.expression = &replaced_expression, .root = 3, .frontier = {1}};
    const cut_region region{.interior = {3, 2}, .edges = {1}, .reads_arguments = true};
    sut.replace_syntax(replaced, region, candidate);
    EXPECT_FALSE(replaced_expression.nodes.contains(2));
    EXPECT_FALSE(replaced_expression.nodes.contains(3));
    EXPECT_EQ(replaced_expression.nodes.at(1), (node{.content = node::param{.index = 0}}));
    EXPECT_EQ(replaced_expression.nodes.at(4), (node{.content = node::param{.index = 1}}));
    EXPECT_EQ(call_at(5).children, (std::vector<node_id>{3, 4}));
    EXPECT_EQ(replaced_expression.nodes.size(), 6u);
}

TEST_F(SyntaxReplacerTest, ACutReadingTheArgumentsGetsANewParamNodePerParameterAfterTheEdges) {
    const cut replaced{.expression = &replaced_expression, .root = 3, .frontier = {1}};
    const cut_region region{.interior = {3, 2}, .edges = {1}, .reads_arguments = true};
    EXPECT_EQ(sut.replace_syntax(replaced, region, candidate),
              (cut_call{.call_node = 100, .param_nodes = {101, 102}}));
    EXPECT_EQ(call_at(100).children, (std::vector<node_id>{1, 101, 102}));
    EXPECT_EQ(replaced_expression.nodes.at(101), (node{.content = node::param{.index = 0}}));
    EXPECT_EQ(replaced_expression.nodes.at(102), (node{.content = node::param{.index = 1}}));
}

TEST_F(SyntaxReplacerTest, ACutReadingTheArgumentsOfAnExpressionWithoutParametersGetsNoParamNodes) {
    replaced_expression.parameter_types.clear();
    const cut replaced{.expression = &replaced_expression, .root = 3, .frontier = {1}};
    const cut_region region{.interior = {3, 2}, .edges = {1}, .reads_arguments = true};
    EXPECT_EQ(sut.replace_syntax(replaced, region, candidate), (cut_call{.call_node = 100, .param_nodes = {}}));
    EXPECT_EQ(call_at(100).children, (std::vector<node_id>{1}));
}

TEST_F(SyntaxReplacerTest, ACutWithNoInputsBecomesACallWithNoChildren) {
    const cut replaced{.expression = &replaced_expression, .root = 3, .frontier = {}};
    const cut_region region{.interior = {3, 1, 2}, .edges = {}, .reads_arguments = false};
    EXPECT_EQ(sut.replace_syntax(replaced, region, candidate), (cut_call{.call_node = 100, .param_nodes = {}}));
    EXPECT_TRUE(call_at(100).children.empty());
    EXPECT_EQ(replaced_expression.nodes.size(), 3u);
}

TEST_F(SyntaxReplacerTest, TheCallsIdIsMadeBeforeTheParamsAndTheSlotIsReplacedBeforeTheInteriorIsErased) {
    const cut replaced{.expression = &replaced_expression, .root = 3, .frontier = {1}};
    const cut_region region{.interior = {3, 2}, .edges = {1}, .reads_arguments = true};
    EXPECT_CALL(replace_node, replace_node(_, 3, 100)).WillOnce([](expression& e, node_id, node_id) {
        EXPECT_TRUE(e.nodes.contains(3));
        EXPECT_TRUE(e.nodes.contains(100));
        EXPECT_TRUE(e.nodes.contains(102));
    });
    sut.replace_syntax(replaced, region, candidate);
}
