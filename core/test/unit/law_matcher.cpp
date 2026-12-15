#include <memory>
#include <optional>
#include <string>
#include <utility>
#include <variant>
#include <vector>
#include <gmock/gmock.h>
#include <gtest/gtest.h>
#include "infrastructure/law_matcher.hpp"

namespace {

using ::testing::_;
using ::testing::NiceMock;
using ::testing::Ref;
using ::testing::Return;

struct MockReadSubtree {
    MOCK_METHOD(term, read_subtree, (const expression&, node_id), (const));
};

// The expression is and(not(not(x0)), and(x1, true)) over two params:
//   10 and(11, 14)   11 not(12)   12 not(13)   13 x0   14 and(15, 16)   15 x1   16 true
struct LawMatcherTest : public ::testing::Test {
    NiceMock<MockReadSubtree> read_subtree;
    law_matcher<NiceMock<MockReadSubtree>> sut{read_subtree};

    std::shared_ptr<const function_definition> and_definition = make_named("and", 2);
    std::shared_ptr<const function_definition> not_definition = make_named("not", 1);
    std::shared_ptr<const function_definition> true_definition = make_named("true", 0);
    std::shared_ptr<const function_definition> or_definition = make_named("or", 2);

    expression model{.parameter_count = 2,
                     .roots = {10},
                     .nodes = {{10, node{.content = node::call{.definition = and_definition, .children = {11, 14}}}},
                               {11, node{.content = node::call{.definition = not_definition, .children = {12}}}},
                               {12, node{.content = node::call{.definition = not_definition, .children = {13}}}},
                               {13, node{.content = node::param{.index = 0}}},
                               {14, node{.content = node::call{.definition = and_definition, .children = {15, 16}}}},
                               {15, node{.content = node::param{.index = 1}}},
                               {16, node{.content = node::call{.definition = true_definition, .children = {}}}}}};

    static std::shared_ptr<const function_definition> make_named(std::string name, size_t parameter_count) {
        return std::make_shared<const function_definition>(function_definition{
            .name = std::move(name), .parameter_count = parameter_count, .callable = {}, .expression = nullptr});
    }
    static term variable(size_t index) {
        return term{.content = term::param{.index = index}};
    }
    static term call(std::shared_ptr<const function_definition> definition, std::vector<term> children) {
        return term{.content = term::call{.definition = std::move(definition), .children = std::move(children)}};
    }
    static size_t param_index(const term& read) {
        return std::get<term::param>(read.content).index;
    }
    static const term::call& call_of(const term& read) {
        return std::get<term::call>(read.content);
    }
};

}

TEST_F(LawMatcherTest, ACallPatternMatchesACallOfTheSameDefinitionAndArity) {
    const law double_negation{.pattern = call(not_definition, {call(not_definition, {variable(0)})}),
                              .rewrite = variable(0)};
    EXPECT_TRUE(sut.match_law(model, 11, double_negation).has_value());
}

TEST_F(LawMatcherTest, ACallPatternRefusesACallOfAnotherDefinition) {
    const law swapped{.pattern = call(or_definition, {variable(0), variable(1)}),
                      .rewrite = call(or_definition, {variable(1), variable(0)})};
    EXPECT_FALSE(sut.match_law(model, 10, swapped).has_value());
}

TEST_F(LawMatcherTest, ACallPatternRefusesACallOfAnotherArity) {
    const law odd{.pattern = call(and_definition, {variable(0)}), .rewrite = variable(0)};
    EXPECT_FALSE(sut.match_law(model, 10, odd).has_value());
}

TEST_F(LawMatcherTest, ACallPatternRefusesAParamNode) {
    const law double_negation{.pattern = call(not_definition, {call(not_definition, {variable(0)})}),
                              .rewrite = variable(0)};
    EXPECT_FALSE(sut.match_law(model, 13, double_negation).has_value());
}

TEST_F(LawMatcherTest, ANestedCallPatternRefusesWhenAnInnerChildDiffers) {
    // not(not(x)) at 12 sees not(x0): its child is a param, not a call of not.
    const law double_negation{.pattern = call(not_definition, {call(not_definition, {variable(0)})}),
                              .rewrite = variable(0)};
    EXPECT_FALSE(sut.match_law(model, 12, double_negation).has_value());
}

TEST_F(LawMatcherTest, TheCutIsInTheGivenExpressionAtTheGivenNode) {
    const law double_negation{.pattern = call(not_definition, {call(not_definition, {variable(0)})}),
                              .rewrite = variable(0)};
    const std::optional<law_match> matched = sut.match_law(model, 11, double_negation);
    ASSERT_TRUE(matched.has_value());
    EXPECT_EQ(matched.value().cut.expression, &model);
    EXPECT_EQ(matched.value().cut.root, 11u);
}

TEST_F(LawMatcherTest, AVariableBecomesAnEdgeAndTheRewriteReadsItsInput) {
    const law double_negation{.pattern = call(not_definition, {call(not_definition, {variable(0)})}),
                              .rewrite = variable(0)};
    const std::optional<law_match> matched = sut.match_law(model, 11, double_negation);
    ASSERT_TRUE(matched.has_value());
    EXPECT_EQ(matched.value().cut.frontier, std::vector<node_id>{13});
    EXPECT_EQ(param_index(matched.value().rewrite), 0u);
}

TEST_F(LawMatcherTest, VariablesBecomeEdgesLeftToRightAndEachReadsItsOwnEdge) {
    // and(x, y) → and(y, x) at 10: x is the edge into 11, y the edge into 14.
    const law commuted{.pattern = call(and_definition, {variable(0), variable(1)}),
                       .rewrite = call(and_definition, {variable(1), variable(0)})};
    const std::optional<law_match> matched = sut.match_law(model, 10, commuted);
    ASSERT_TRUE(matched.has_value());
    EXPECT_EQ(matched.value().cut.frontier, (std::vector<node_id>{11, 14}));
    const term::call& rewrite = call_of(matched.value().rewrite);
    EXPECT_EQ(rewrite.definition, and_definition);
    ASSERT_EQ(rewrite.children.size(), 2u);
    EXPECT_EQ(param_index(rewrite.children[0]), 1u);
    EXPECT_EQ(param_index(rewrite.children[1]), 0u);
}

TEST_F(LawMatcherTest, EdgesAreNumberedInMatchOrderNotByTheLawsVariableIndices) {
    // The pattern names variable 5 first and variable 2 second.
    const law commuted{.pattern = call(and_definition, {variable(5), variable(2)}),
                       .rewrite = call(and_definition, {variable(2), variable(5)})};
    const std::optional<law_match> matched = sut.match_law(model, 10, commuted);
    ASSERT_TRUE(matched.has_value());
    const term::call& rewrite = call_of(matched.value().rewrite);
    EXPECT_EQ(param_index(rewrite.children[0]), 1u);
    EXPECT_EQ(param_index(rewrite.children[1]), 0u);
}

TEST_F(LawMatcherTest, AVariableNamedTwiceGivesTwoEdgesAndTheRewriteReadsTheFirst) {
    const law idempotence{.pattern = call(and_definition, {variable(0), variable(0)}), .rewrite = variable(0)};
    const std::optional<law_match> matched = sut.match_law(model, 14, idempotence);
    ASSERT_TRUE(matched.has_value());
    EXPECT_EQ(matched.value().cut.frontier, (std::vector<node_id>{15, 16}));
    EXPECT_EQ(param_index(matched.value().rewrite), 0u);
}

TEST_F(LawMatcherTest, AConstantInThePatternMatchesTheSameNullaryCall) {
    const law identity{.pattern = call(and_definition, {variable(0), call(true_definition, {})}),
                       .rewrite = variable(0)};
    const std::optional<law_match> matched = sut.match_law(model, 14, identity);
    ASSERT_TRUE(matched.has_value());
    EXPECT_EQ(matched.value().cut.frontier, std::vector<node_id>{15});
    EXPECT_EQ(param_index(matched.value().rewrite), 0u);
}

TEST_F(LawMatcherTest, AConstantInThePatternRefusesAnythingElse) {
    const law identity{.pattern = call(and_definition, {variable(0), call(true_definition, {})}),
                       .rewrite = variable(0)};
    EXPECT_FALSE(sut.match_law(model, 10, identity).has_value());
}

TEST_F(LawMatcherTest, ARewriteKeepsItsConstantsAndCalls) {
    const law grown{.pattern = variable(0),
                              .rewrite = call(and_definition, {variable(0), call(true_definition, {})})};
    ON_CALL(read_subtree, read_subtree(_, _)).WillByDefault(Return(variable(1)));
    const std::optional<law_match> matched = sut.match_law(model, 15, grown);
    ASSERT_TRUE(matched.has_value());
    const term::call& rewrite = call_of(matched.value().rewrite);
    EXPECT_EQ(rewrite.definition, and_definition);
    ASSERT_EQ(rewrite.children.size(), 2u);
    EXPECT_EQ(call_of(rewrite.children[1]).definition, true_definition);
    EXPECT_TRUE(call_of(rewrite.children[1]).children.empty());
}

TEST_F(LawMatcherTest, APatternThatIsAVariableAloneMatchesAnyNodeWithNoEdges) {
    const law growing{.pattern = variable(0),
                      .rewrite = call(not_definition, {call(not_definition, {variable(0)})})};
    ON_CALL(read_subtree, read_subtree(_, _)).WillByDefault(Return(variable(0)));
    const std::optional<law_match> on_call = sut.match_law(model, 10, growing);
    const std::optional<law_match> on_param = sut.match_law(model, 13, growing);
    ASSERT_TRUE(on_call.has_value());
    ASSERT_TRUE(on_param.has_value());
    EXPECT_TRUE(on_call.value().cut.frontier.empty());
    EXPECT_TRUE(on_param.value().cut.frontier.empty());
    EXPECT_EQ(on_param.value().cut.root, 13u);
}

TEST_F(LawMatcherTest, APatternThatIsAVariableAloneBindsTheSubtreeReadIntoTheRewrite) {
    const law growing{.pattern = variable(0),
                      .rewrite = call(not_definition, {call(not_definition, {variable(0)})})};
    EXPECT_CALL(read_subtree, read_subtree(Ref(model), 14))
        .WillOnce(Return(call(or_definition, {variable(1), variable(0)})));
    const std::optional<law_match> matched = sut.match_law(model, 14, growing);
    ASSERT_TRUE(matched.has_value());
    const term::call& outer = call_of(matched.value().rewrite);
    EXPECT_EQ(outer.definition, not_definition);
    const term::call& inner = call_of(outer.children[0]);
    EXPECT_EQ(inner.definition, not_definition);
    const term::call& bound = call_of(inner.children[0]);
    EXPECT_EQ(bound.definition, or_definition);
    EXPECT_EQ(param_index(bound.children[0]), 1u);
    EXPECT_EQ(param_index(bound.children[1]), 0u);
}

TEST_F(LawMatcherTest, APatternThatIsAVariableAloneCopiesTheSubtreeWhereverTheRewriteNamesIt) {
    const law growing{.pattern = variable(0), .rewrite = call(and_definition, {variable(0), variable(0)})};
    EXPECT_CALL(read_subtree, read_subtree(Ref(model), 11)).WillOnce(Return(call(true_definition, {})));
    const std::optional<law_match> matched = sut.match_law(model, 11, growing);
    ASSERT_TRUE(matched.has_value());
    const term::call& rewrite = call_of(matched.value().rewrite);
    EXPECT_EQ(rewrite.definition, and_definition);
    ASSERT_EQ(rewrite.children.size(), 2u);
    EXPECT_EQ(call_of(rewrite.children[0]).definition, true_definition);
    EXPECT_EQ(call_of(rewrite.children[1]).definition, true_definition);
}

TEST_F(LawMatcherTest, ACallPatternReadsNoSubtree) {
    const law double_negation{.pattern = call(not_definition, {call(not_definition, {variable(0)})}),
                              .rewrite = variable(0)};
    EXPECT_CALL(read_subtree, read_subtree(_, _)).Times(0);
    sut.match_law(model, 11, double_negation);
}
