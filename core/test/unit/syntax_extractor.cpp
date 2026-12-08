#include <memory>
#include <string>
#include <typeindex>
#include <utility>
#include <vector>
#include <gmock/gmock.h>
#include <gtest/gtest.h>
#include "infrastructure/syntax_extractor.hpp"
#include "value_objects/type.hpp"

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
struct MockReplaceSyntax {
    MOCK_METHOD(cut_call, replace_syntax, (const cut&, const cut_region&, std::shared_ptr<const function_definition>));
};

// The source is f(g(p0, r), p1) over nodes: 1 = p0, 2 = a reference, 3 = g(1, 2), 4 = p1, 5 = f(3, 4). New IDs
// start at 100: the edges' params first, then the interior's copies.
struct SyntaxExtractorTest : public ::testing::Test {
    NiceMock<MockMakeId> make_id;
    NiceMock<MockMakeDefinition> make_definition;
    NiceMock<MockReplaceSyntax> replace_syntax;
    syntax_extractor<NiceMock<MockMakeId>, NiceMock<MockMakeDefinition>, NiceMock<MockReplaceSyntax>> sut{
        make_id, make_definition, replace_syntax};

    type first_type{.content = std::type_index(typeid(int))};
    type second_type{.content = std::type_index(typeid(bool))};
    type third_type{.content = std::type_index(typeid(char))};
    std::shared_ptr<const function_definition> named = make_named("f");
    std::shared_ptr<const function_definition> helper = make_named("helper");
    expression source{.parameter_types = {&first_type, &second_type},
                      .root = 5,
                      .nodes = {{1, node{.content = node::param{.index = 0}}},
                                {2, node{.content = node::reference{.definition = named}}},
                                {3, node{.content = node::call{.definition = named, .children = {1, 2}}}},
                                {4, node{.content = node::param{.index = 1}}},
                                {5, node{.content = node::call{.definition = named, .children = {3, 4}}}}}};
    expression source_before = source;
    cut_call call{.call_node = 900, .param_nodes = {901, 902}};
    node_id next_id = 100;
    std::shared_ptr<expression> helper_expression;

    std::shared_ptr<const function_definition> make_named(const char* name) const {
        return std::make_shared<const function_definition>(
            function_definition{.name = name, .function_type = nullptr, .callable = {}, .expression = nullptr});
    }
    void SetUp() override {
        ON_CALL(make_id, make_id()).WillByDefault([this]() { return next_id++; });
        ON_CALL(make_definition, make_definition(_, _))
            .WillByDefault([this](std::string, std::shared_ptr<expression> made) {
                helper_expression = std::move(made);
                return helper;
            });
        ON_CALL(replace_syntax, replace_syntax(_, _, _)).WillByDefault(Return(call));
    }
    const std::vector<node_id>& children(node_id id) const {
        return std::get<node::call>(helper_expression->nodes.at(id).content).children;
    }
};

}

TEST_F(SyntaxExtractorTest, TheHelpersExpressionIsTheInteriorCopiedInItsOrderOverAParamPerEdge) {
    // The cut is f(3, 4) and p1, down to the edge 3: helper(e, a, b) = f(e, b).
    const cut extracted{.expression = &source, .root = 5, .frontier = {3}};
    const cut_region region{.interior = {5, 4}, .edges = {3}, .reads_arguments = true};
    const function_signature signature{.parameter_types = {&third_type, &first_type, &second_type},
                                       .return_type = &first_type};
    const extracted_cut made = sut.extract_syntax(extracted, region, signature, "helper");
    EXPECT_EQ(made.copied, (std::vector<std::pair<node_id, node_id>>{{5, 101}, {4, 102}}));
    EXPECT_EQ(made.edge_params, (std::vector<node_id>{100}));
    EXPECT_EQ(helper_expression->parameter_types, signature.parameter_types);
    EXPECT_EQ(helper_expression->root, 101u);
    EXPECT_EQ(children(101), (std::vector<node_id>{100, 102}));
    EXPECT_EQ(helper_expression->nodes.at(100), (node{.content = node::param{.index = 0}}));
    EXPECT_EQ(helper_expression->nodes.size(), 3u);
}

TEST_F(SyntaxExtractorTest, AParamOfTheSourceMovesPastTheEdgesParams) {
    const cut extracted{.expression = &source, .root = 5, .frontier = {3}};
    const cut_region region{.interior = {5, 4}, .edges = {3}, .reads_arguments = true};
    const function_signature signature{.parameter_types = {&third_type, &first_type, &second_type},
                                       .return_type = &first_type};
    sut.extract_syntax(extracted, region, signature, "helper");
    EXPECT_EQ(helper_expression->nodes.at(102), (node{.content = node::param{.index = 2}}));
}

TEST_F(SyntaxExtractorTest, EdgesBecomeParamsInTheEdgesOrderAndReferencesAreCopied) {
    // The cut is g(1, 2) down to the edge 1, with the reference inside.
    const cut extracted{.expression = &source, .root = 3, .frontier = {1}};
    const cut_region region{.interior = {3, 2}, .edges = {1}, .reads_arguments = true};
    const function_signature signature{.parameter_types = {&first_type, &first_type, &second_type},
                                       .return_type = &first_type};
    const extracted_cut made = sut.extract_syntax(extracted, region, signature, "helper");
    EXPECT_EQ(made.copied, (std::vector<std::pair<node_id, node_id>>{{3, 101}, {2, 102}}));
    EXPECT_EQ(helper_expression->nodes.at(102), (node{.content = node::reference{.definition = named}}));
    EXPECT_EQ(children(101), (std::vector<node_id>{100, 102}));
    EXPECT_EQ(helper_expression->root, 101u);
}

TEST_F(SyntaxExtractorTest, TwoEdgesGetTheirParamsInOrder) {
    const cut extracted{.expression = &source, .root = 5, .frontier = {3, 4}};
    const cut_region region{.interior = {5}, .edges = {3, 4}, .reads_arguments = false};
    const function_signature signature{.parameter_types = {&third_type, &second_type}, .return_type = &first_type};
    const extracted_cut made = sut.extract_syntax(extracted, region, signature, "helper");
    EXPECT_EQ(made.edge_params, (std::vector<node_id>{100, 101}));
    EXPECT_EQ(helper_expression->nodes.at(100), (node{.content = node::param{.index = 0}}));
    EXPECT_EQ(helper_expression->nodes.at(101), (node{.content = node::param{.index = 1}}));
    EXPECT_EQ(children(102), (std::vector<node_id>{100, 101}));
}

TEST_F(SyntaxExtractorTest, ACutWithNoEdgesKeepsItsParamsIndicesAndGetsNoEdgeParams) {
    // The cut is the whole source: helper(a, b) = f(g(a, r), b).
    const cut extracted{.expression = &source, .root = 5, .frontier = {}};
    const cut_region region{.interior = {5, 3, 1, 2, 4}, .edges = {}, .reads_arguments = true};
    const function_signature signature{.parameter_types = {&first_type, &second_type}, .return_type = &first_type};
    const extracted_cut made = sut.extract_syntax(extracted, region, signature, "helper");
    EXPECT_TRUE(made.edge_params.empty());
    EXPECT_EQ(made.copied, (std::vector<std::pair<node_id, node_id>>{{5, 100}, {3, 101}, {1, 102}, {2, 103}, {4, 104}}));
    EXPECT_EQ(helper_expression->root, 100u);
    EXPECT_EQ(children(100), (std::vector<node_id>{101, 104}));
    EXPECT_EQ(children(101), (std::vector<node_id>{102, 103}));
    EXPECT_EQ(helper_expression->nodes.at(102), (node{.content = node::param{.index = 0}}));
    EXPECT_EQ(helper_expression->nodes.at(104), (node{.content = node::param{.index = 1}}));
    EXPECT_EQ(helper_expression->nodes.size(), 5u);
}

TEST_F(SyntaxExtractorTest, ACutOfOneParamIsAHelperThatReadsTheArgument) {
    const cut extracted{.expression = &source, .root = 4, .frontier = {}};
    const cut_region region{.interior = {4}, .edges = {}, .reads_arguments = true};
    const function_signature signature{.parameter_types = {&first_type, &second_type}, .return_type = &second_type};
    sut.extract_syntax(extracted, region, signature, "helper");
    EXPECT_EQ(helper_expression->root, 100u);
    EXPECT_EQ(helper_expression->nodes,
              (std::map<node_id, node>{{100, node{.content = node::param{.index = 1}}}}));
}

TEST_F(SyntaxExtractorTest, TheDefinitionIsMadeFromTheFinishedExpressionUnderTheName) {
    const cut extracted{.expression = &source, .root = 5, .frontier = {3, 4}};
    const cut_region region{.interior = {5}, .edges = {3, 4}, .reads_arguments = false};
    const function_signature signature{.parameter_types = {&third_type, &second_type}, .return_type = &first_type};
    EXPECT_CALL(make_definition, make_definition(std::string("named"), _))
        .WillOnce([this](std::string, std::shared_ptr<expression> made) {
            EXPECT_EQ(made->nodes.size(), 3u);
            EXPECT_EQ(made->root, 102u);
            helper_expression = std::move(made);
            return helper;
        });
    const extracted_cut made = sut.extract_syntax(extracted, region, signature, "named");
    EXPECT_EQ(made.helper, helper);
}

TEST_F(SyntaxExtractorTest, ACallToTheHelperReplacesTheCutAndTheSourceIsNotEditedOtherwise) {
    const cut extracted{.expression = &source, .root = 5, .frontier = {3, 4}};
    const cut_region region{.interior = {5}, .edges = {3, 4}, .reads_arguments = false};
    const function_signature signature{.parameter_types = {&third_type, &second_type}, .return_type = &first_type};
    EXPECT_CALL(replace_syntax, replace_syntax(extracted, region, helper)).WillOnce(Return(call));
    const extracted_cut made = sut.extract_syntax(extracted, region, signature, "helper");
    EXPECT_EQ(made.call, call);
    EXPECT_EQ(source, source_before);
}

TEST_F(SyntaxExtractorTest, TheDefinitionIsMadeBeforeTheSyntaxIsReplaced) {
    const cut extracted{.expression = &source, .root = 5, .frontier = {3, 4}};
    const cut_region region{.interior = {5}, .edges = {3, 4}, .reads_arguments = false};
    const function_signature signature{.parameter_types = {&third_type, &second_type}, .return_type = &first_type};
    {
        ::testing::InSequence ordered;
        EXPECT_CALL(make_definition, make_definition(_, _)).WillOnce(Return(helper));
        EXPECT_CALL(replace_syntax, replace_syntax(_, _, helper)).WillOnce(Return(call));
    }
    sut.extract_syntax(extracted, region, signature, "helper");
}
