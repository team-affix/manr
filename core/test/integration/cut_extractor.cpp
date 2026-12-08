#include <any>
#include <cstddef>
#include <memory>
#include <optional>
#include <typeindex>
#include <utility>
#include <variant>
#include <vector>
#include <gtest/gtest.h>
#include "infrastructure/call_inliner.hpp"
#include "infrastructure/candidate_fitter.hpp"
#include "infrastructure/cut_extractor.hpp"
#include "infrastructure/cut_reader.hpp"
#include "infrastructure/cut_replacer.hpp"
#include "infrastructure/cycle_detector.hpp"
#include "infrastructure/definition_maker.hpp"
#include "infrastructure/equality_table.hpp"
#include "infrastructure/evaluation_finder.hpp"
#include "infrastructure/example_fitter.hpp"
#include "infrastructure/function_applier.hpp"
#include "infrastructure/id_maker.hpp"
#include "infrastructure/model_tracer.hpp"
#include "infrastructure/node_replacer.hpp"
#include "infrastructure/primitive_maker.hpp"
#include "infrastructure/record_extractor.hpp"
#include "infrastructure/record_inliner.hpp"
#include "infrastructure/record_replacer.hpp"
#include "infrastructure/region_finder.hpp"
#include "infrastructure/row_reader.hpp"
#include "infrastructure/signature_finder.hpp"
#include "infrastructure/slack_finder.hpp"
#include "infrastructure/step_counter.hpp"
#include "infrastructure/syntax_extractor.hpp"
#include "infrastructure/syntax_inliner.hpp"
#include "infrastructure/syntax_replacer.hpp"
#include "infrastructure/trace.hpp"
#include "infrastructure/tracing_evaluator.hpp"
#include "infrastructure/type_finder.hpp"
#include "infrastructure/type_pool.hpp"
#include "infrastructure/value_comparer.hpp"

namespace {

using definition_t = std::shared_ptr<const function_definition>;
using expression_t = std::shared_ptr<expression>;
using definition_maker_t = definition_maker<tracing_evaluator, type_finder, type_pool>;
using value_comparer_t = value_comparer<equality_table>;
using example_fitter_t = example_fitter<value_comparer_t>;
using model_tracer_t = model_tracer<example_fitter_t, trace, trace>;
using slack_finder_t = slack_finder<trace, step_counter>;
using signature_finder_t = signature_finder<type_finder>;
using row_reader_t = row_reader<step_counter>;
using cut_reader_t = cut_reader<region_finder, signature_finder_t, trace, evaluation_finder, row_reader_t>;
using candidate_fitter_t =
    candidate_fitter<cycle_detector, slack_finder_t, example_fitter_t, evaluation_finder, row_reader_t>;
using syntax_replacer_t = syntax_replacer<id_maker, node_replacer>;
using cut_replacer_t = cut_replacer<syntax_replacer_t, record_replacer>;
using syntax_extractor_t = syntax_extractor<id_maker, definition_maker_t, syntax_replacer_t>;
using record_extractor_t = record_extractor<record_replacer>;
using cut_extractor_t = cut_extractor<region_finder, signature_finder_t, trace, evaluation_finder, row_reader_t,
                                      slack_finder_t, syntax_extractor_t, record_extractor_t>;
using syntax_inliner_t = syntax_inliner<id_maker, node_replacer>;
using call_inliner_t = call_inliner<syntax_inliner_t, trace, evaluation_finder, record_inliner>;

// Extracting a cut with every real component, alone, undone by inlining, and feeding a replacement. Declared in
// dependency order.
struct CutExtractorIntegrationTest : public ::testing::Test {
    size_t step_budget = 60;

    type_pool types;
    equality_table equalities;
    id_maker ids;
    node_replacer nodes;
    type_finder node_types;
    tracing_evaluator evaluator;
    definition_maker_t definitions{evaluator, node_types, types};
    primitive_maker primitives;
    function_applier applier;
    value_comparer_t comparer{equalities};
    example_fitter_t example_fitting{comparer};
    trace kept;
    model_tracer_t tracer{example_fitting, kept, kept};
    step_counter steps;
    slack_finder_t slacks{kept, steps};
    evaluation_finder evaluations;
    cycle_detector cycles;
    region_finder regions;
    signature_finder_t signatures{node_types};
    row_reader_t rows{steps};
    cut_reader_t reader{regions, signatures, kept, evaluations, rows};
    candidate_fitter_t candidate_fitting{cycles, slacks, example_fitting, evaluations, rows};
    syntax_replacer_t syntax_replacing{ids, nodes};
    record_replacer record_replacing;
    cut_replacer_t replacer{syntax_replacing, record_replacing};
    syntax_inliner_t syntax_inlining{ids, nodes};
    record_inliner record_inlining;
    call_inliner_t inliner{syntax_inlining, kept, evaluations, record_inlining};
    syntax_extractor_t syntax_extracting{ids, definitions, syntax_replacing};
    record_extractor_t record_extracting{record_replacing};
    cut_extractor_t sut{regions, signatures, kept, evaluations, rows, slacks, syntax_extracting, record_extracting};

    const type* int_type = types.intern(type{.content = std::type_index(typeid(int))});
    const type* constant_type = function_type({}, int_type);
    const type* unary_type = function_type({int_type}, int_type);
    const type* binary_type = function_type({int_type, int_type}, int_type);
    const type* applying_type = function_type({unary_type, int_type}, int_type);

    definition_t one = primitives.make_primitive(
        "one", constant_type, [](record&, size_t&, const std::any*) { return std::any(1); });
    definition_t two = primitives.make_primitive(
        "two", constant_type, [](record&, size_t&, const std::any*) { return std::any(2); });
    definition_t add = primitives.make_primitive("add", binary_type, [](record&, size_t&, const std::any* arguments) {
        return std::any(std::any_cast<int>(arguments[0]) + std::any_cast<int>(arguments[1]));
    });
    definition_t first = primitives.make_primitive(
        "first", binary_type, [](record&, size_t&, const std::any* arguments) { return arguments[0]; });
    // apply(f, x) = f(x) and apply_twice(f, x) = f(f(x)): higher-order primitives.
    definition_t apply = primitives.make_primitive(
        "apply", applying_type, [this](record& owner, size_t& remaining_steps, const std::any* arguments) {
            return applier.apply_function(std::any_cast<function_value>(arguments[0]), owner, remaining_steps,
                                          {arguments[1]});
        });
    definition_t apply_twice = primitives.make_primitive(
        "apply_twice", applying_type, [this](record& owner, size_t& remaining_steps, const std::any* arguments) {
            const function_value applied = std::any_cast<function_value>(arguments[0]);
            const std::any once = applier.apply_function(applied, owner, remaining_steps, {arguments[1]});
            return applier.apply_function(applied, owner, remaining_steps, {once});
        });

    definition_t model;
    std::vector<example> examples{example{.inputs = {std::any(1)}, .output = {}},
                                  example{.inputs = {std::any(5)}, .output = {}},
                                  example{.inputs = {std::any(-3)}, .output = {}}};

    void SetUp() override {
        equalities.insert(typeid(int), type_equality{.equals = [](const std::any& left, const std::any& right) {
                              return std::any_cast<int>(left) == std::any_cast<int>(right);
                          }});
    }

    const type* function_type(std::vector<const type*> parameter_types, const type* return_type) {
        return types.intern(type{.content = function_signature{.parameter_types = std::move(parameter_types),
                                                               .return_type = return_type}});
    }
    expression_t make_expression(std::vector<const type*> parameter_types) {
        return std::make_shared<expression>(
            expression{.parameter_types = std::move(parameter_types), .root = 0, .nodes = {}});
    }
    node_id param(expression& e, size_t index) {
        const node_id id = ids.make_id();
        e.nodes.emplace(id, node{.content = node::param{.index = index}});
        return id;
    }
    node_id call(expression& e, definition_t definition, std::vector<node_id> children) {
        const node_id id = ids.make_id();
        e.nodes.emplace(id, node{.content = node::call{.definition = std::move(definition),
                                                       .children = std::move(children)}});
        return id;
    }
    node_id reference(expression& e, definition_t definition) {
        const node_id id = ids.make_id();
        e.nodes.emplace(id, node{.content = node::reference{.definition = std::move(definition)}});
        return id;
    }
    // Makes the model, with outputs x + `offset`, and traces it on the examples.
    void trace_model(const expression_t& e, int offset) {
        model = definitions.make_definition("model", e);
        for (example& seen : examples)
            seen.output = std::any_cast<int>(seen.inputs[0]) + offset;
        ASSERT_TRUE(tracer.trace_model(*model, examples, step_budget));
    }
    size_t slack_sum() {
        size_t sum = 0;
        for (const record& root : kept.get_records())
            sum += slacks.find_slack(root);
        return sum;
    }
    size_t count_evaluations(const expression_t& e) {
        size_t count = 0;
        for (record& root : kept.get_records())
            count += evaluations.find_evaluations(root, e.get(), {}).size();
        return count;
    }
    // The kept trace must be what tracing the model afresh on the same examples gives: record for record, the same
    // outputs, steps, evaluations (expression, arguments) and node IDs.
    void expect_trace_is_fresh() {
        trace fresh;
        model_tracer_t fresh_tracer{example_fitting, fresh, fresh};
        ASSERT_TRUE(fresh_tracer.trace_model(*model, examples, kept.get_budget()));
        ASSERT_EQ(kept.get_records().size(), fresh.get_records().size());
        const auto same_value = [this](const type* compared, const std::any& left, const std::any& right) {
            if (std::holds_alternative<std::type_index>(compared->content))
                return comparer.compare_values(compared, left, right);
            const function_value& left_function = std::any_cast<const function_value&>(left);
            const function_value& right_function = std::any_cast<const function_value&>(right);
            return left_function.definition == right_function.definition &&
                   left_function.captured.size() == right_function.captured.size();
        };
        struct compared_t {
            const record* kept;
            const record* fresh;
            const type* output_type;
        };
        std::vector<compared_t> pending;
        const type* const return_type = std::get<function_signature>(model->function_type->content).return_type;
        for (size_t index = 0; index < fresh.get_records().size(); ++index)
            pending.push_back(compared_t{&kept.get_records()[index], &fresh.get_records()[index], return_type});
        while (!pending.empty()) {
            const compared_t compared = pending.back();
            pending.pop_back();
            EXPECT_TRUE(same_value(compared.output_type, compared.kept->output, compared.fresh->output));
            EXPECT_EQ(compared.kept->steps, compared.fresh->steps);
            ASSERT_EQ(compared.kept->evaluations.size(), compared.fresh->evaluations.size());
            for (size_t index = 0; index < compared.fresh->evaluations.size(); ++index) {
                const evaluation& kept_evaluation = *compared.kept->evaluations[index];
                const evaluation& fresh_evaluation = *compared.fresh->evaluations[index];
                const expression& e = *fresh_evaluation.expression;
                ASSERT_EQ(kept_evaluation.expression.get(), &e);
                ASSERT_EQ(kept_evaluation.arguments.size(), fresh_evaluation.arguments.size());
                for (size_t argument = 0; argument < fresh_evaluation.arguments.size(); ++argument)
                    EXPECT_TRUE(same_value(e.parameter_types.at(argument), kept_evaluation.arguments[argument],
                                           fresh_evaluation.arguments[argument]));
                ASSERT_EQ(kept_evaluation.records.size(), fresh_evaluation.records.size());
                auto kept_record = kept_evaluation.records.begin();
                for (const auto& [id, fresh_record] : fresh_evaluation.records) {
                    ASSERT_EQ(kept_record->first, id);
                    pending.push_back(compared_t{&kept_record->second, &fresh_record, node_types.find_type(e, id)});
                    ++kept_record;
                }
            }
        }
    }
};

}

TEST_F(CutExtractorIntegrationTest, ACutBecomesAHelperAndACallToIt) {
    // model(x) = (x + 1) + 1; the inner add is extracted down to x: helper(a, b) = a + 1.
    const expression_t e = make_expression({int_type});
    const node_id x = param(*e, 0);
    const node_id inner = call(*e, add, {x, call(*e, one, {})});
    e->root = call(*e, add, {inner, call(*e, one, {})});
    trace_model(e, 2);
    const size_t slack_before = slack_sum();

    const definition_t helper =
        sut.try_extract_cut(cut{.expression = e.get(), .root = inner, .frontier = {x}}, "helper");
    ASSERT_NE(helper, nullptr);
    EXPECT_EQ(helper->name, "helper");
    EXPECT_EQ(helper->function_type, binary_type);
    ASSERT_NE(helper->expression, nullptr);
    EXPECT_EQ(helper->expression->nodes.size(), 3u);
    // add(helper(x, x'), one)
    EXPECT_EQ(e->nodes.size(), 5u);
    EXPECT_FALSE(e->nodes.contains(inner));
    const node::call& outer = std::get<node::call>(e->nodes.at(e->root).content);
    const node::call& placed = std::get<node::call>(e->nodes.at(outer.children.front()).content);
    EXPECT_EQ(placed.definition, helper);
    ASSERT_EQ(placed.children.size(), 2u);
    EXPECT_EQ(placed.children.front(), x);
    EXPECT_EQ(count_evaluations(helper->expression), 3u);
    EXPECT_EQ(slack_sum(), slack_before - 3);
    expect_trace_is_fresh();
}

TEST_F(CutExtractorIntegrationTest, ExtractingThenInliningGivesBackTheSyntaxTheRecordsAndTheSlack) {
    const expression_t e = make_expression({int_type});
    const node_id x = param(*e, 0);
    const node_id inner = call(*e, add, {x, call(*e, one, {})});
    e->root = call(*e, add, {inner, call(*e, one, {})});
    trace_model(e, 2);
    const size_t slack_before = slack_sum();

    definition_t helper = sut.try_extract_cut(cut{.expression = e.get(), .root = inner, .frontier = {x}}, "helper");
    ASSERT_NE(helper, nullptr);
    const std::weak_ptr<const function_definition> watched = helper;
    helper.reset();
    const node_id placed = std::get<node::call>(e->nodes.at(e->root).content).children.front();
    EXPECT_TRUE(inliner.try_inline_call(*e, placed));

    EXPECT_EQ(e->nodes.size(), 5u);
    const node::call& outer = std::get<node::call>(e->nodes.at(e->root).content);
    const node::call& restored = std::get<node::call>(e->nodes.at(outer.children.front()).content);
    EXPECT_EQ(restored.definition, add);
    EXPECT_EQ(restored.children.front(), x);
    EXPECT_EQ(slack_sum(), slack_before);
    // Neither the syntax nor the trace keeps the helper.
    EXPECT_TRUE(watched.expired());
    expect_trace_is_fresh();
}

TEST_F(CutExtractorIntegrationTest, ACutWithNoLeafGivesAHelperOverItsEdgesAlone) {
    // The outer add of (x + 1) + 1, down to both children: helper(a, b) = a + b.
    const expression_t e = make_expression({int_type});
    const node_id inner = call(*e, add, {param(*e, 0), call(*e, one, {})});
    const node_id constant = call(*e, one, {});
    const node_id root = call(*e, add, {inner, constant});
    e->root = root;
    trace_model(e, 2);

    const definition_t helper =
        sut.try_extract_cut(cut{.expression = e.get(), .root = root, .frontier = {inner, constant}}, "helper");
    ASSERT_NE(helper, nullptr);
    EXPECT_EQ(helper->function_type, binary_type);
    EXPECT_EQ(helper->expression->nodes.size(), 3u);
    EXPECT_EQ(e->nodes.size(), 5u);
    EXPECT_EQ(std::get<node::call>(e->nodes.at(e->root).content).children, (std::vector<node_id>{inner, constant}));
    expect_trace_is_fresh();
}

TEST_F(CutExtractorIntegrationTest, ACutThatReadsAParamTwiceIsExtractedAndInlinedBack) {
    // model(x) = first(x, x + x); x + x is extracted with no frontier: helper(a) = a + a.
    const expression_t e = make_expression({int_type});
    const node_id doubled = call(*e, add, {param(*e, 0), param(*e, 0)});
    e->root = call(*e, first, {param(*e, 0), doubled});
    trace_model(e, 0);
    const size_t slack_before = slack_sum();

    const definition_t helper =
        sut.try_extract_cut(cut{.expression = e.get(), .root = doubled, .frontier = {}}, "helper");
    ASSERT_NE(helper, nullptr);
    EXPECT_EQ(helper->function_type, unary_type);
    expect_trace_is_fresh();
    const node_id placed = std::get<node::call>(e->nodes.at(e->root).content).children.back();
    EXPECT_TRUE(inliner.try_inline_call(*e, placed));
    EXPECT_EQ(e->nodes.size(), 5u);
    EXPECT_EQ(slack_sum(), slack_before);
    expect_trace_is_fresh();
}

TEST_F(CutExtractorIntegrationTest, ATraceRecordWithNoStepLeftRefusesAndNothingChanges) {
    // model(x) = x + 1 wrapped in 19 first(_, x + 1): 1 + 2 + 19 * 3 = 60 steps, the whole budget.
    const expression_t e = make_expression({int_type});
    const node_id x = param(*e, 0);
    const node_id sum = call(*e, add, {x, call(*e, one, {})});
    node_id value = sum;
    for (size_t count = 0; count < 19; ++count)
        value = call(*e, first, {value, call(*e, add, {param(*e, 0), call(*e, one, {})})});
    e->root = value;
    trace_model(e, 1);
    ASSERT_EQ(slack_sum(), 0u);
    const expression before = *e;

    EXPECT_EQ(sut.try_extract_cut(cut{.expression = e.get(), .root = sum, .frontier = {x}}, "helper"), nullptr);
    EXPECT_EQ(*e, before);
    expect_trace_is_fresh();
}

TEST_F(CutExtractorIntegrationTest, ATraceRecordNeedsAStepForEachOfItsRows) {
    // model(x) = increment(increment(x)) spends 7 steps; the cut in increment has two rows under each trace record.
    const expression_t increment_expression = make_expression({int_type});
    const node_id y = param(*increment_expression, 0);
    const node_id sum = call(*increment_expression, add, {y, call(*increment_expression, one, {})});
    increment_expression->root = sum;
    const definition_t increment = definitions.make_definition("increment", increment_expression);
    const expression_t e = make_expression({int_type});
    e->root = call(*e, increment, {call(*e, increment, {param(*e, 0)})});
    const cut extracted{.expression = increment_expression.get(), .root = sum, .frontier = {y}};

    step_budget = 8;
    trace_model(e, 2);
    const expression before = *increment_expression;
    EXPECT_EQ(sut.try_extract_cut(extracted, "helper"), nullptr);
    EXPECT_EQ(*increment_expression, before);
    expect_trace_is_fresh();

    step_budget = 9;
    trace_model(e, 2);
    const definition_t helper = sut.try_extract_cut(extracted, "helper");
    ASSERT_NE(helper, nullptr);
    EXPECT_EQ(count_evaluations(helper->expression), 6u);
    EXPECT_EQ(slack_sum(), 0u);
    expect_trace_is_fresh();
}

TEST_F(CutExtractorIntegrationTest, ACutInAnExpressionThatRunsInsideItselfIsExtractedInEveryEvaluation) {
    // twice(f, x) = apply(f, apply(f, x)); bump(y) = twice(increment, y); model(x) = twice(bump, x).
    // The outer apply of twice is extracted down to the inner one; the evaluations it made move with its record.
    const expression_t increment_expression = make_expression({int_type});
    increment_expression->root =
        call(*increment_expression, add, {param(*increment_expression, 0), call(*increment_expression, one, {})});
    const definition_t increment = definitions.make_definition("increment", increment_expression);
    const expression_t twice_expression = make_expression({unary_type, int_type});
    const node_id inner = call(*twice_expression, apply, {param(*twice_expression, 0), param(*twice_expression, 1)});
    const node_id outer = call(*twice_expression, apply, {param(*twice_expression, 0), inner});
    twice_expression->root = outer;
    const definition_t twice = definitions.make_definition("twice", twice_expression);
    const expression_t bump_expression = make_expression({int_type});
    bump_expression->root =
        call(*bump_expression, twice, {reference(*bump_expression, increment), param(*bump_expression, 0)});
    const definition_t bump = definitions.make_definition("bump", bump_expression);
    const expression_t e = make_expression({int_type});
    e->root = call(*e, twice, {reference(*e, bump), param(*e, 0)});
    trace_model(e, 4);
    const size_t slack_before = slack_sum();

    const definition_t helper =
        sut.try_extract_cut(cut{.expression = twice_expression.get(), .root = outer, .frontier = {inner}}, "helper");
    ASSERT_NE(helper, nullptr);
    EXPECT_EQ(helper->function_type, function_type({int_type, unary_type, int_type}, int_type));
    EXPECT_EQ(count_evaluations(helper->expression), 9u);
    EXPECT_EQ(count_evaluations(twice_expression), 9u);
    EXPECT_EQ(slack_sum(), slack_before - 9);
    expect_trace_is_fresh();

    EXPECT_TRUE(inliner.try_inline_call(*twice_expression, twice_expression->root));
    EXPECT_EQ(twice_expression->nodes.size(), 5u);
    EXPECT_EQ(count_evaluations(helper->expression), 0u);
    EXPECT_EQ(slack_sum(), slack_before);
    expect_trace_is_fresh();
}

TEST_F(CutExtractorIntegrationTest, AnExtractedHelperCanStandInForAnotherCutThatAgreesWithIt) {
    // model(x) = (x + 1) + 1: the inner add becomes helper(a, b) = a + 1, which then replaces the outer add, cut
    // down to the call put in its place.
    const expression_t e = make_expression({int_type});
    const node_id x = param(*e, 0);
    const node_id inner = call(*e, add, {x, call(*e, one, {})});
    const node_id root = call(*e, add, {inner, call(*e, one, {})});
    e->root = root;
    trace_model(e, 2);

    const definition_t helper =
        sut.try_extract_cut(cut{.expression = e.get(), .root = inner, .frontier = {x}}, "helper");
    ASSERT_NE(helper, nullptr);
    const node_id placed = std::get<node::call>(e->nodes.at(root).content).children.front();
    std::optional<replacement> fitted = candidate_fitting.fit_candidate(
        reader.read_cut(cut{.expression = e.get(), .root = root, .frontier = {placed}}), helper);
    ASSERT_TRUE(fitted.has_value());
    replacer.replace_cut(std::move(fitted.value()));
    EXPECT_EQ(count_evaluations(helper->expression), 6u);
    expect_trace_is_fresh();
}

TEST_F(CutExtractorIntegrationTest, ACutWhoseOutputIsAFunctionIsExtracted) {
    // model(x) = apply(increment, x); the reference is extracted: helper(a) gives increment.
    const expression_t increment_expression = make_expression({int_type});
    increment_expression->root =
        call(*increment_expression, add, {param(*increment_expression, 0), call(*increment_expression, one, {})});
    const definition_t increment = definitions.make_definition("increment", increment_expression);
    const expression_t e = make_expression({int_type});
    const node_id named = reference(*e, increment);
    e->root = call(*e, apply, {named, param(*e, 0)});
    trace_model(e, 1);

    const definition_t helper =
        sut.try_extract_cut(cut{.expression = e.get(), .root = named, .frontier = {}}, "helper");
    ASSERT_NE(helper, nullptr);
    EXPECT_EQ(helper->function_type, function_type({int_type}, unary_type));
    EXPECT_EQ(count_evaluations(increment_expression), 3u);
    expect_trace_is_fresh();
}

TEST_F(CutExtractorIntegrationTest, ACutInAnExpressionTheModelDoesNotRunIsExtractedWithNoRows) {
    const expression_t e = make_expression({int_type});
    e->root = call(*e, add, {param(*e, 0), call(*e, one, {})});
    trace_model(e, 1);
    const size_t slack_before = slack_sum();
    const expression_t spare = make_expression({int_type});
    const node_id sum = call(*spare, add, {param(*spare, 0), call(*spare, one, {})});
    spare->root = sum;

    const definition_t helper =
        sut.try_extract_cut(cut{.expression = spare.get(), .root = sum, .frontier = {}}, "helper");
    ASSERT_NE(helper, nullptr);
    EXPECT_EQ(spare->nodes.size(), 2u);
    EXPECT_EQ(count_evaluations(helper->expression), 0u);
    EXPECT_EQ(slack_sum(), slack_before);
    expect_trace_is_fresh();
}
