#include <memory>
#include <string>
#include <vector>
#include <gmock/gmock.h>
#include <gtest/gtest.h>
#include "infrastructure/cut_syntax_extractor.hpp"

namespace {

using ::testing::_;
using ::testing::NiceMock;
using ::testing::Return;

struct MockMakeNodeId {
    MOCK_METHOD(node_id, make_node_id, ());
};
struct MockMakeBodyDefinition {
    MOCK_METHOD(std::shared_ptr<const function_definition>, make_body_definition,
                (std::string, std::shared_ptr<body>));
};
struct MockReplaceSyntax {
    MOCK_METHOD(planted_call, replace_syntax,
                (const cut&, const cut_region&, std::shared_ptr<const function_definition>));
};

// The source is f(g(p0, r), p1) over nodes: 1 = p0, 2 = a reference, 3 = g(1, 2), 4 = p1, 5 = f(3, 4). New IDs
// start at 100: the edges' params first, then the interior's copies.
struct CutSyntaxExtractorTest : public ::testing::Test {
    NiceMock<MockMakeNodeId> make_node_id;
    NiceMock<MockMakeBodyDefinition> make_body_definition;
    NiceMock<MockReplaceSyntax> replace_syntax;
    cut_syntax_extractor<NiceMock<MockMakeNodeId>, NiceMock<MockMakeBodyDefinition>, NiceMock<MockReplaceSyntax>>
        sut{make_node_id, make_body_definition, replace_syntax};

    type first_type{.content = std::type_index(typeid(int))};
    type second_type{.content = std::type_index(typeid(bool))};
    type third_type{.content = std::type_index(typeid(char))};
    std::shared_ptr<const function_definition> named = make_definition("f");
    std::shared_ptr<const function_definition> helper = make_definition("helper");
    body source{{&first_type, &second_type}};
    planted_call planted{.call_node = 900, .param_nodes = {901, 902}};
    node_id next_id = 100;
    std::shared_ptr<body> helper_body;

    std::shared_ptr<const function_definition> make_definition(const char* name) const {
        return std::make_shared<const function_definition>(
            function_definition{.name = name, .function_type = nullptr, .callable = {}});
    }
    void SetUp() override {
        source.insert_node(1, node{.content = node::param{.index = 0}});
        source.insert_node(2, node{.content = node::reference{.definition = named}});
        source.insert_node(3, node{.content = node::call{.definition = named, .children = {1, 2}}});
        source.insert_node(4, node{.content = node::param{.index = 1}});
        source.insert_node(5, node{.content = node::call{.definition = named, .children = {3, 4}}});
        source.set_root(5);
        ON_CALL(make_node_id, make_node_id()).WillByDefault([this]() { return next_id++; });
        ON_CALL(make_body_definition, make_body_definition(_, _))
            .WillByDefault([this](std::string, std::shared_ptr<body> syntax) {
                helper_body = std::move(syntax);
                return helper;
            });
        ON_CALL(replace_syntax, replace_syntax(_, _, _)).WillByDefault(Return(planted));
    }
    const std::vector<node_id>& children(node_id id) const {
        return std::get<node::call>(helper_body->get_node(id).content).children;
    }
};

}

TEST_F(CutSyntaxExtractorTest, TheHelpersBodyIsTheInteriorCopiedInItsOrderOverAParamPerEdge) {
    // The cut is f(3, 4) and p1, down to the edge 3: helper(e, a, b) = f(e, b).
    const cut extracted{.body = &source, .root = 5, .frontier = {3}};
    const cut_region region{.interior = {5, 4}, .edges = {3}, .reads_arguments = true};
    const function_signature signature{.parameter_types = {&third_type, &first_type, &second_type},
                                       .return_type = &first_type};
    const extracted_cut made = sut.extract_syntax(extracted, region, signature, "helper");
    EXPECT_EQ(made.copied, (std::vector<std::pair<node_id, node_id>>{{5, 101}, {4, 102}}));
    EXPECT_EQ(made.edge_params, (std::vector<node_id>{100}));
    EXPECT_EQ(helper_body->get_parameter_types(), signature.parameter_types);
    EXPECT_EQ(helper_body->get_root(), 101u);
    EXPECT_EQ(children(101), (std::vector<node_id>{100, 102}));
    EXPECT_EQ(helper_body->get_node(100), (node{.content = node::param{.index = 0}}));
    EXPECT_EQ(helper_body->get_nodes().size(), 3u);
}

TEST_F(CutSyntaxExtractorTest, AParamOfTheSourceMovesPastTheEdgesParams) {
    const cut extracted{.body = &source, .root = 5, .frontier = {3}};
    const cut_region region{.interior = {5, 4}, .edges = {3}, .reads_arguments = true};
    const function_signature signature{.parameter_types = {&third_type, &first_type, &second_type},
                                       .return_type = &first_type};
    sut.extract_syntax(extracted, region, signature, "helper");
    EXPECT_EQ(helper_body->get_node(102), (node{.content = node::param{.index = 2}}));
}

TEST_F(CutSyntaxExtractorTest, EdgesBecomeParamsInTheEdgesOrderAndReferencesAreCopied) {
    // The cut is g(1, 2) down to the edge 1, with the reference inside.
    const cut extracted{.body = &source, .root = 3, .frontier = {1}};
    const cut_region region{.interior = {3, 2}, .edges = {1}, .reads_arguments = true};
    const function_signature signature{.parameter_types = {&first_type, &first_type, &second_type},
                                       .return_type = &first_type};
    const extracted_cut made = sut.extract_syntax(extracted, region, signature, "helper");
    EXPECT_EQ(made.copied, (std::vector<std::pair<node_id, node_id>>{{3, 101}, {2, 102}}));
    EXPECT_EQ(helper_body->get_node(102), (node{.content = node::reference{.definition = named}}));
    EXPECT_EQ(children(101), (std::vector<node_id>{100, 102}));
}

TEST_F(CutSyntaxExtractorTest, TwoEdgesGetTheirParamsInOrder) {
    const cut extracted{.body = &source, .root = 5, .frontier = {3, 4}};
    const cut_region region{.interior = {5}, .edges = {3, 4}, .reads_arguments = false};
    const function_signature signature{.parameter_types = {&third_type, &second_type}, .return_type = &first_type};
    const extracted_cut made = sut.extract_syntax(extracted, region, signature, "helper");
    EXPECT_EQ(made.edge_params, (std::vector<node_id>{100, 101}));
    EXPECT_EQ(helper_body->get_node(100), (node{.content = node::param{.index = 0}}));
    EXPECT_EQ(helper_body->get_node(101), (node{.content = node::param{.index = 1}}));
}

TEST_F(CutSyntaxExtractorTest, TheDefinitionIsMadeFromTheFinishedBodyUnderTheName) {
    const cut extracted{.body = &source, .root = 5, .frontier = {3, 4}};
    const cut_region region{.interior = {5}, .edges = {3, 4}, .reads_arguments = false};
    const function_signature signature{.parameter_types = {&third_type, &second_type}, .return_type = &first_type};
    EXPECT_CALL(make_body_definition, make_body_definition(std::string("named"), _))
        .WillOnce([this](std::string, std::shared_ptr<body> syntax) {
            EXPECT_EQ(syntax->get_nodes().size(), 3u);
            EXPECT_EQ(syntax->get_root(), 102u);
            helper_body = std::move(syntax);
            return helper;
        });
    const extracted_cut made = sut.extract_syntax(extracted, region, signature, "named");
    EXPECT_EQ(made.helper, helper);
    EXPECT_EQ(made.helper_body, helper_body);
}

TEST_F(CutSyntaxExtractorTest, ACallToTheHelperReplacesTheCutAndTheSourceIsNotEditedOtherwise) {
    const cut extracted{.body = &source, .root = 5, .frontier = {3, 4}};
    const cut_region region{.interior = {5}, .edges = {3, 4}, .reads_arguments = false};
    const function_signature signature{.parameter_types = {&third_type, &second_type}, .return_type = &first_type};
    EXPECT_CALL(replace_syntax, replace_syntax(extracted, region, helper)).WillOnce(Return(planted));
    const extracted_cut made = sut.extract_syntax(extracted, region, signature, "helper");
    EXPECT_EQ(made.planted, planted);
    EXPECT_EQ(source.get_nodes().size(), 5u);
}
