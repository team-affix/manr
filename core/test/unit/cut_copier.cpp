#include <map>
#include <memory>
#include <string>
#include <utility>
#include <vector>
#include <gmock/gmock.h>
#include <gtest/gtest.h>
#include "infrastructure/cut_copier.hpp"

namespace {

using ::testing::_;
using ::testing::NiceMock;
using ::testing::Return;

struct MockMakeId {
    MOCK_METHOD(node_id, make_id, ());
};
struct MockMakeDefinition {
    MOCK_METHOD(std::shared_ptr<const function_definition>, make_definition, (std::string, std::shared_ptr<expression>));
};

// The source is f(g(p0, h()), p1) over nodes: 1 = p0, 2 = h(), a call with no children, 3 = g(1, 2), 4 = p1, 5 = f(3, 4). New IDs
// start at 100: the edges' params first, then the interior's copies. The definition made is `helper`, and its
// expression is kept in `helper_expression`.
struct CutCopierTest : public ::testing::Test {
    NiceMock<MockMakeId> make_id;
    NiceMock<MockMakeDefinition> make_definition;
    cut_copier<NiceMock<MockMakeId>, NiceMock<MockMakeDefinition>> sut{make_id, make_definition};

    std::shared_ptr<const function_definition> named = make_named("f");
    std::shared_ptr<const function_definition> helper = make_named("helper");
    expression source{.parameter_count = 2,
                      .roots = {5},
                      .nodes = {{1, node{.content = node::param{.index = 0}}},
                                {2, node{.content = node::call{.definition = named, .children = {}}}},
                                {3, node{.content = node::call{.definition = named, .children = {1, 2}}}},
                                {4, node{.content = node::param{.index = 1}}},
                                {5, node{.content = node::call{.definition = named, .children = {3, 4}}}}}};
    expression source_before = source;
    node_id next_id = 100;
    std::shared_ptr<expression> helper_expression;

    std::shared_ptr<const function_definition> make_named(const char* name) const {
        return std::make_shared<const function_definition>(
            function_definition{.name = name, .parameter_count = 0, .callable = {}, .expression = nullptr});
    }
    void SetUp() override {
        ON_CALL(make_id, make_id()).WillByDefault([this]() { return next_id++; });
        ON_CALL(make_definition, make_definition(_, _))
            .WillByDefault([this](std::string, std::shared_ptr<expression> made) {
                helper_expression = std::move(made);
                return helper;
            });
    }
    const std::vector<node_id>& children(node_id id) const {
        return std::get<node::call>(helper_expression->nodes.at(id).content).children;
    }
};

}

TEST_F(CutCopierTest, TheHelpersExpressionIsTheInteriorCopiedInItsOrderOverAParamPerEdge) {
    // The cut is f(3, 4) and p1, down to the edge 3: helper(e, a, b) = f(e, b).
    const cut copied{.expression = &source, .root = 5, .frontier = {3}};
    const cut_region region{.interior = {5, 4}, .edges = {3}, .reads_arguments = true};
    const function_signature signature{.parameter_count = 3};
    const copied_cut made = sut.copy_cut(copied, region, signature, "helper");
    EXPECT_EQ(made.copied, (std::vector<std::pair<node_id, node_id>>{{5, 101}, {4, 102}}));
    EXPECT_EQ(made.edge_params, (std::vector<node_id>{100}));
    EXPECT_EQ(helper_expression->parameter_count, signature.parameter_count);
    EXPECT_EQ(helper_expression->roots, (std::vector<node_id>{101}));
    EXPECT_EQ(children(101), (std::vector<node_id>{100, 102}));
    EXPECT_EQ(helper_expression->nodes.at(100), (node{.content = node::param{.index = 0}}));
    EXPECT_EQ(helper_expression->nodes.size(), 3u);
}

TEST_F(CutCopierTest, AParamOfTheSourceMovesPastTheEdgesParams) {
    const cut copied{.expression = &source, .root = 5, .frontier = {3}};
    const cut_region region{.interior = {5, 4}, .edges = {3}, .reads_arguments = true};
    const function_signature signature{.parameter_count = 3};
    sut.copy_cut(copied, region, signature, "helper");
    EXPECT_EQ(helper_expression->nodes.at(102), (node{.content = node::param{.index = 2}}));
}

TEST_F(CutCopierTest, EdgesBecomeParamsInTheEdgesOrderAndLeavesAreCopied) {
    // The cut is g(1, 2) down to the edge 1, with the leaf h() inside.
    const cut copied{.expression = &source, .root = 3, .frontier = {1}};
    const cut_region region{.interior = {3, 2}, .edges = {1}, .reads_arguments = true};
    const function_signature signature{.parameter_count = 3};
    const copied_cut made = sut.copy_cut(copied, region, signature, "helper");
    EXPECT_EQ(made.copied, (std::vector<std::pair<node_id, node_id>>{{3, 101}, {2, 102}}));
    EXPECT_EQ(helper_expression->nodes.at(102), (node{.content = node::call{.definition = named, .children = {}}}));
    EXPECT_EQ(children(101), (std::vector<node_id>{100, 102}));
    EXPECT_EQ(helper_expression->roots, (std::vector<node_id>{101}));
}

TEST_F(CutCopierTest, TwoEdgesGetTheirParamsInOrder) {
    const cut copied{.expression = &source, .root = 5, .frontier = {3, 4}};
    const cut_region region{.interior = {5}, .edges = {3, 4}, .reads_arguments = false};
    const function_signature signature{.parameter_count = 2};
    const copied_cut made = sut.copy_cut(copied, region, signature, "helper");
    EXPECT_EQ(made.edge_params, (std::vector<node_id>{100, 101}));
    EXPECT_EQ(helper_expression->nodes.at(100), (node{.content = node::param{.index = 0}}));
    EXPECT_EQ(helper_expression->nodes.at(101), (node{.content = node::param{.index = 1}}));
    EXPECT_EQ(children(102), (std::vector<node_id>{100, 101}));
}

TEST_F(CutCopierTest, ACutWithNoEdgesKeepsItsParamsIndicesAndGetsNoEdgeParams) {
    // The cut is the whole source: helper(a, b) = f(g(a, h()), b).
    const cut copied{.expression = &source, .root = 5, .frontier = {}};
    const cut_region region{.interior = {5, 3, 1, 2, 4}, .edges = {}, .reads_arguments = true};
    const function_signature signature{.parameter_count = 2};
    const copied_cut made = sut.copy_cut(copied, region, signature, "helper");
    EXPECT_TRUE(made.edge_params.empty());
    EXPECT_EQ(made.copied, (std::vector<std::pair<node_id, node_id>>{{5, 100}, {3, 101}, {1, 102}, {2, 103}, {4, 104}}));
    EXPECT_EQ(helper_expression->roots, (std::vector<node_id>{100}));
    EXPECT_EQ(children(100), (std::vector<node_id>{101, 104}));
    EXPECT_EQ(children(101), (std::vector<node_id>{102, 103}));
    EXPECT_EQ(helper_expression->nodes.at(102), (node{.content = node::param{.index = 0}}));
    EXPECT_EQ(helper_expression->nodes.at(104), (node{.content = node::param{.index = 1}}));
    EXPECT_EQ(helper_expression->nodes.size(), 5u);
}

TEST_F(CutCopierTest, ACutOfOneParamIsAHelperThatReadsTheArgument) {
    const cut copied{.expression = &source, .root = 4, .frontier = {}};
    const cut_region region{.interior = {4}, .edges = {}, .reads_arguments = true};
    const function_signature signature{.parameter_count = 2};
    sut.copy_cut(copied, region, signature, "helper");
    EXPECT_EQ(helper_expression->roots, (std::vector<node_id>{100}));
    EXPECT_EQ(helper_expression->nodes,
              (std::map<node_id, node>{{100, node{.content = node::param{.index = 1}}}}));
}

TEST_F(CutCopierTest, TheDefinitionIsMadeFromTheFinishedExpressionUnderTheName) {
    const cut copied{.expression = &source, .root = 5, .frontier = {3, 4}};
    const cut_region region{.interior = {5}, .edges = {3, 4}, .reads_arguments = false};
    const function_signature signature{.parameter_count = 2};
    EXPECT_CALL(make_definition, make_definition(std::string("named"), _))
        .WillOnce([this](std::string, std::shared_ptr<expression> made) {
            EXPECT_EQ(made->nodes.size(), 3u);
            EXPECT_EQ(made->roots, (std::vector<node_id>{102}));
            helper_expression = std::move(made);
            return helper;
        });
    const copied_cut made = sut.copy_cut(copied, region, signature, "named");
    EXPECT_EQ(made.helper, helper);
}

TEST_F(CutCopierTest, TheSourceIsLeftAsItIs) {
    const cut copied{.expression = &source, .root = 3, .frontier = {1}};
    const cut_region region{.interior = {3, 2}, .edges = {1}, .reads_arguments = true};
    const function_signature signature{.parameter_count = 3};
    const copied_cut made = sut.copy_cut(copied, region, signature, "helper");
    EXPECT_EQ(source, source_before);
    for (const auto& [inside, copy] : made.copied)
        EXPECT_FALSE(source.nodes.contains(copy));
}

TEST_F(CutCopierTest, EveryNodeOfTheHelperHasANewId) {
    const cut copied{.expression = &source, .root = 5, .frontier = {}};
    const cut_region region{.interior = {5, 3, 1, 2, 4}, .edges = {}, .reads_arguments = true};
    const function_signature signature{.parameter_count = 2};
    EXPECT_CALL(make_id, make_id()).Times(5);
    sut.copy_cut(copied, region, signature, "helper");
    for (const auto& [id, made] : helper_expression->nodes)
        EXPECT_GE(id, 100u);
}

TEST_F(CutCopierTest, TheMadeDefinitionIsTheHelper) {
    const cut copied{.expression = &source, .root = 5, .frontier = {3, 4}};
    const cut_region region{.interior = {5}, .edges = {3, 4}, .reads_arguments = false};
    const function_signature signature{.parameter_count = 2};
    EXPECT_EQ(sut.copy_cut(copied, region, signature, "helper").helper, helper);
}

TEST_F(CutCopierTest, CopyingTheSameCutTwiceMakesTwoHelpersWithDistinctIds) {
    const cut copied{.expression = &source, .root = 5, .frontier = {3, 4}};
    const cut_region region{.interior = {5}, .edges = {3, 4}, .reads_arguments = false};
    const function_signature signature{.parameter_count = 2};
    const copied_cut first = sut.copy_cut(copied, region, signature, "helper");
    const copied_cut second = sut.copy_cut(copied, region, signature, "helper");
    EXPECT_EQ(first.copied, (std::vector<std::pair<node_id, node_id>>{{5, 102}}));
    EXPECT_EQ(second.copied, (std::vector<std::pair<node_id, node_id>>{{5, 105}}));
    EXPECT_EQ(second.edge_params, (std::vector<node_id>{103, 104}));
}
