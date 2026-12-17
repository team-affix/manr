#include <memory>
#include <optional>
#include <string>
#include <utility>
#include <variant>
#include <vector>
#include <gtest/gtest.h>
#include "infrastructure/dag_law_matcher.hpp"

namespace {

// Shared syntax over two params, where 3 is read three times:
//   1 x0   2 x1   3 not(1)   4 not(3)   5 and(4, 2)   6 and(3, 3)   7 true   8 or(6, 7)
struct DagLawMatcherTest : public ::testing::Test {
    dag_law_matcher sut;
    std::shared_ptr<const function_definition> and_definition = make_named("and", 2);
    std::shared_ptr<const function_definition> or_definition = make_named("or", 2);
    std::shared_ptr<const function_definition> not_definition = make_named("not", 1);
    std::shared_ptr<const function_definition> true_definition = make_named("true", 0);
    expression model{.parameter_count = 2, .roots = {5, 8}, .nodes = {}};

    static std::shared_ptr<const function_definition> make_named(std::string name, size_t parameter_count) {
        return std::make_shared<const function_definition>(function_definition{
            .name = std::move(name), .parameter_count = parameter_count, .callable = {}, .expression = nullptr});
    }
    static term variable(size_t index) { return term{.content = term::param{.index = index}}; }
    static term call(std::shared_ptr<const function_definition> definition, std::vector<term> children) {
        return term{.content = term::call{.definition = std::move(definition), .children = std::move(children)}};
    }
    // Whether two terms are the same tree; a term has no `operator==`.
    static bool same(const term& left, const term& right) {
        const term::param* const left_param = std::get_if<term::param>(&left.content);
        const term::param* const right_param = std::get_if<term::param>(&right.content);
        if (left_param != nullptr || right_param != nullptr)
            return left_param != nullptr && right_param != nullptr && left_param->index == right_param->index;
        const term::call& left_call = std::get<term::call>(left.content);
        const term::call& right_call = std::get<term::call>(right.content);
        if (left_call.definition != right_call.definition) return false;
        if (left_call.children.size() != right_call.children.size()) return false;
        for (size_t slot = 0; slot < left_call.children.size(); ++slot)
            if (!same(left_call.children[slot], right_call.children[slot])) return false;
        return true;
    }
    void add_call(node_id id, std::shared_ptr<const function_definition> definition, std::vector<node_id> children) {
        model.nodes.emplace(id, node{.content = node::call{.definition = std::move(definition), .children = children}});
    }
    void SetUp() override {
        model.nodes.emplace(1, node{.content = node::param{.index = 0}});
        model.nodes.emplace(2, node{.content = node::param{.index = 1}});
        add_call(3, not_definition, {1});
        add_call(4, not_definition, {3});
        add_call(5, and_definition, {4, 2});
        add_call(6, and_definition, {3, 3});
        add_call(7, true_definition, {});
        add_call(8, or_definition, {6, 7});
    }
};

}

TEST_F(DagLawMatcherTest, ACallPatternMatchesACallOfTheSameDefinitionAndBindsItsVariablesToTheFrontier) {
    const law doubled{.pattern = call(not_definition, {call(not_definition, {variable(0)})}), .rewrite = variable(0)};
    const std::optional<law_match> matched = sut.match_law(model, 4, doubled);
    ASSERT_TRUE(matched.has_value());
    EXPECT_EQ(matched.value().cut, (cut{.expression = &model, .root = 4, .frontier = {1}}));
    EXPECT_TRUE(same(matched.value().rewrite, variable(0)));
}

TEST_F(DagLawMatcherTest, ACallPatternRefusesAnotherDefinitionAnotherArityOrAParam) {
    const law swapped{.pattern = call(or_definition, {variable(0), variable(1)}),
                      .rewrite = call(or_definition, {variable(1), variable(0)})};
    EXPECT_FALSE(sut.match_law(model, 5, swapped).has_value());
    const law odd{.pattern = call(and_definition, {variable(0)}), .rewrite = variable(0)};
    EXPECT_FALSE(sut.match_law(model, 5, odd).has_value());
    const law negated{.pattern = call(not_definition, {variable(0)}), .rewrite = variable(0)};
    EXPECT_FALSE(sut.match_law(model, 1, negated).has_value());
}

TEST_F(DagLawMatcherTest, TheInputsAreTheFrontierInTheOrderAWalkFromTheRootFirstMeetsIt) {
    // and(y, x) -> and(x, y) at 5: y meets 4 first, so 4 is input 0 and x's 2 input 1.
    const law swapped{.pattern = call(and_definition, {variable(1), variable(0)}),
                      .rewrite = call(and_definition, {variable(0), variable(1)})};
    const std::optional<law_match> matched = sut.match_law(model, 5, swapped);
    ASSERT_TRUE(matched.has_value());
    EXPECT_EQ(matched.value().cut.frontier, (std::vector<node_id>{4, 2}));
    EXPECT_TRUE(same(matched.value().rewrite, call(and_definition, {variable(1), variable(0)})));
}

TEST_F(DagLawMatcherTest, AVariableNamedTwiceOnOneNodeIsOneInput) {
    const law idempotent{.pattern = call(and_definition, {variable(0), variable(0)}), .rewrite = variable(0)};
    const std::optional<law_match> matched = sut.match_law(model, 6, idempotent);
    ASSERT_TRUE(matched.has_value());
    EXPECT_EQ(matched.value().cut.frontier, (std::vector<node_id>{3}));
    EXPECT_TRUE(same(matched.value().rewrite, variable(0)));
}

TEST_F(DagLawMatcherTest, AVariableNamedTwiceOnTwoNodesMakesTheSecondAnotherInputAndReadsTheFirst) {
    const law idempotent{.pattern = call(and_definition, {variable(0), variable(0)}), .rewrite = variable(0)};
    const std::optional<law_match> matched = sut.match_law(model, 5, idempotent);
    ASSERT_TRUE(matched.has_value());
    EXPECT_EQ(matched.value().cut.frontier, (std::vector<node_id>{4, 2}));
    EXPECT_TRUE(same(matched.value().rewrite, variable(0)));
}

TEST_F(DagLawMatcherTest, ANodeAPatternCallCoversAndAVariableMatchesIsNoMatchWhicheverComesFirst) {
    // At 6 = and(3, 3): not(x) covers 3 in one slot while y matches it in the other.
    const law covered_first{.pattern = call(and_definition, {call(not_definition, {variable(0)}), variable(1)}),
                            .rewrite = variable(1)};
    EXPECT_FALSE(sut.match_law(model, 6, covered_first).has_value());
    const law bound_first{.pattern = call(and_definition, {variable(1), call(not_definition, {variable(0)})}),
                          .rewrite = variable(1)};
    EXPECT_FALSE(sut.match_law(model, 6, bound_first).has_value());
}

TEST_F(DagLawMatcherTest, AVariableAloneMatchesACallAsItsContentOverItsDistinctChildren) {
    const law doubling{.pattern = variable(0),
                       .rewrite = call(not_definition, {call(not_definition, {variable(0)})})};
    const std::optional<law_match> matched = sut.match_law(model, 6, doubling);
    ASSERT_TRUE(matched.has_value());
    EXPECT_EQ(matched.value().cut, (cut{.expression = &model, .root = 6, .frontier = {3}}));
    const term read = call(and_definition, {variable(0), variable(0)});
    EXPECT_TRUE(same(matched.value().rewrite, call(not_definition, {call(not_definition, {read})})));
}

TEST_F(DagLawMatcherTest, AVariableAloneMatchesAParamAsTheArgumentItReadsWithNoFrontier) {
    const law doubling{.pattern = variable(0),
                       .rewrite = call(not_definition, {call(not_definition, {variable(0)})})};
    const std::optional<law_match> matched = sut.match_law(model, 2, doubling);
    ASSERT_TRUE(matched.has_value());
    EXPECT_TRUE(matched.value().cut.frontier.empty());
    EXPECT_TRUE(same(matched.value().rewrite, call(not_definition, {call(not_definition, {variable(1)})})));
}

TEST_F(DagLawMatcherTest, AVariableAloneMatchesACallWithNoChildrenAsItself) {
    const law doubling{.pattern = variable(0),
                       .rewrite = call(not_definition, {call(not_definition, {variable(0)})})};
    const std::optional<law_match> matched = sut.match_law(model, 7, doubling);
    ASSERT_TRUE(matched.has_value());
    EXPECT_TRUE(matched.value().cut.frontier.empty());
    const term made = call(not_definition, {call(not_definition, {call(true_definition, {})})});
    EXPECT_TRUE(same(matched.value().rewrite, made));
}
