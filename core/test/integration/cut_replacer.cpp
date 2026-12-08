#include <any>
#include <cstddef>
#include <memory>
#include <optional>
#include <typeindex>
#include <utility>
#include <variant>
#include <vector>
#include <gtest/gtest.h>
#include "infrastructure/candidate_fitter.hpp"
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
#include "infrastructure/record_replacer.hpp"
#include "infrastructure/region_finder.hpp"
#include "infrastructure/row_reader.hpp"
#include "infrastructure/signature_finder.hpp"
#include "infrastructure/slack_finder.hpp"
#include "infrastructure/step_counter.hpp"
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

// Reading a cut, fitting a candidate and writing the replacement, with every real component. Declared in dependency
// order.
struct CutReplacerIntegrationTest : public ::testing::Test {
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
    cut_replacer_t sut{syntax_replacing, record_replacing};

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

TEST_F(CutReplacerIntegrationTest, TheTracedModelIsFresh) {
    const expression_t e = make_expression({int_type});
    e->root = call(*e, add, {call(*e, add, {param(*e, 0), call(*e, one, {})}), call(*e, one, {})});
    trace_model(e, 2);
    EXPECT_EQ(slack_sum(), 3 * (step_budget - 5));
    expect_trace_is_fresh();
}

TEST_F(CutReplacerIntegrationTest, ACutIsReplacedByACallToACandidateThatAgrees) {
    // model(x) = (x + 1) + 1; the whole expression is cut, keeping x as an edge; candidate(a, b) = a + 2.
    const expression_t e = make_expression({int_type});
    const node_id x = param(*e, 0);
    const node_id root = call(*e, add, {call(*e, add, {x, call(*e, one, {})}), call(*e, one, {})});
    e->root = root;
    trace_model(e, 2);

    const expression_t candidate_expression = make_expression({int_type, int_type});
    candidate_expression->root =
        call(*candidate_expression, add, {param(*candidate_expression, 0), call(*candidate_expression, two, {})});
    const definition_t candidate = definitions.make_definition("candidate", candidate_expression);

    const traced_cut traced = reader.read_cut(cut{.expression = e.get(), .root = root, .frontier = {x}});
    EXPECT_EQ(traced.signature, std::get<function_signature>(binary_type->content));
    ASSERT_EQ(traced.rows.size(), 3u);
    EXPECT_EQ(traced.rows[0].interior_steps, 4u);
    std::optional<replacement> fitted = candidate_fitting.fit_candidate(traced, candidate);
    ASSERT_TRUE(fitted.has_value());
    EXPECT_EQ(fitted.value().rows.size(), 3u);
    const size_t slack_before = slack_sum();
    sut.replace_cut(std::move(fitted.value()));

    // model(x) = candidate(x, x): the call, the edge and the new param.
    EXPECT_EQ(e->nodes.size(), 3u);
    const node::call& placed = std::get<node::call>(e->nodes.at(e->root).content);
    EXPECT_EQ(placed.definition, candidate);
    ASSERT_EQ(placed.children.size(), 2u);
    EXPECT_EQ(placed.children.front(), x);
    EXPECT_EQ(std::get<node::param>(e->nodes.at(placed.children.back()).content).index, 0u);
    // Four steps freed and three spent (the call, add, two) in each of three rows.
    EXPECT_EQ(slack_sum(), slack_before + 3);
    EXPECT_EQ(count_evaluations(candidate_expression), 3u);
    expect_trace_is_fresh();
}

TEST_F(CutReplacerIntegrationTest, ACandidateThatDisagreesOnOneRowIsRefusedAndNothingChanges) {
    const expression_t e = make_expression({int_type});
    const node_id x = param(*e, 0);
    const node_id root = call(*e, add, {call(*e, add, {x, call(*e, one, {})}), call(*e, one, {})});
    e->root = root;
    trace_model(e, 2);

    // a + 2 where a is not negative, a itself otherwise: agrees on the first two rows, not on x = -3.
    const definition_t candidate = primitives.make_primitive(
        "candidate", binary_type, [](record&, size_t&, const std::any* arguments) {
            const int value = std::any_cast<int>(arguments[0]);
            return std::any(value < 0 ? value : value + 2);
        });
    const traced_cut traced = reader.read_cut(cut{.expression = e.get(), .root = root, .frontier = {x}});
    EXPECT_FALSE(candidate_fitting.fit_candidate(traced, candidate).has_value());
    EXPECT_EQ(e->nodes.size(), 5u);
    EXPECT_EQ(e->root, root);
    expect_trace_is_fresh();
}

TEST_F(CutReplacerIntegrationTest, ACandidateThatAgreesOnlyOnTheSeenInputsIsAccepted) {
    // model(x) = x + 1 on one example.
    examples.resize(1);
    const expression_t e = make_expression({int_type});
    const node_id sum = call(*e, add, {param(*e, 0), call(*e, one, {})});
    e->root = sum;
    trace_model(e, 1);

    // The one row has x = 1 and gives 2: candidate(a) = two() agrees there and nowhere else.
    const expression_t candidate_expression = make_expression({int_type});
    candidate_expression->root = call(*candidate_expression, two, {});
    const definition_t candidate = definitions.make_definition("candidate", candidate_expression);
    const traced_cut traced = reader.read_cut(cut{.expression = e.get(), .root = sum, .frontier = {}});
    EXPECT_TRUE(traced.region.reads_arguments);
    std::optional<replacement> fitted = candidate_fitting.fit_candidate(traced, candidate);
    ASSERT_TRUE(fitted.has_value());
    sut.replace_cut(std::move(fitted.value()));
    EXPECT_EQ(e->nodes.size(), 2u);
    expect_trace_is_fresh();
}

TEST_F(CutReplacerIntegrationTest, APrimitiveCanBeTheCandidate) {
    // model(x) = (x + 1) + 1; cut the outer add down to both of its children: add itself stands in.
    const expression_t e = make_expression({int_type});
    const node_id inner = call(*e, add, {param(*e, 0), call(*e, one, {})});
    const node_id constant = call(*e, one, {});
    const node_id root = call(*e, add, {inner, constant});
    e->root = root;
    trace_model(e, 2);

    const traced_cut traced =
        reader.read_cut(cut{.expression = e.get(), .root = root, .frontier = {inner, constant}});
    EXPECT_FALSE(traced.region.reads_arguments);
    std::optional<replacement> fitted = candidate_fitting.fit_candidate(traced, add);
    ASSERT_TRUE(fitted.has_value());
    const size_t slack_before = slack_sum();
    sut.replace_cut(std::move(fitted.value()));
    EXPECT_EQ(e->nodes.size(), 5u);
    EXPECT_FALSE(e->nodes.contains(root));
    EXPECT_EQ(std::get<node::call>(e->nodes.at(e->root).content).children, (std::vector<node_id>{inner, constant}));
    EXPECT_EQ(slack_sum(), slack_before);
    expect_trace_is_fresh();
}

TEST_F(CutReplacerIntegrationTest, ACandidateOfTheWrongTypeIsRefused) {
    const expression_t e = make_expression({int_type});
    const node_id x = param(*e, 0);
    const node_id root = call(*e, add, {x, call(*e, one, {})});
    e->root = root;
    trace_model(e, 1);
    const traced_cut traced = reader.read_cut(cut{.expression = e.get(), .root = root, .frontier = {x}});
    EXPECT_FALSE(candidate_fitting.fit_candidate(traced, one).has_value());
    EXPECT_EQ(e->nodes.size(), 3u);
    expect_trace_is_fresh();
}

TEST_F(CutReplacerIntegrationTest, ACandidateThatSpendsMoreThanTheSlackAndTheFreedStepsIsRefused) {
    // model(x) = x + 1 spends 3 steps of 60 with its own call.
    const expression_t e = make_expression({int_type});
    const node_id x = param(*e, 0);
    const node_id root = call(*e, add, {x, call(*e, one, {})});
    e->root = root;
    trace_model(e, 1);

    // slow(a, b) = a + 1 wrapped in 30 first(_, b + 1): 1 + 2 + 30 * 3 = 93 steps with its call, over the 59 it has.
    const expression_t slow_expression = make_expression({int_type, int_type});
    node_id value = call(*slow_expression, add, {param(*slow_expression, 0), call(*slow_expression, one, {})});
    for (size_t count = 0; count < 30; ++count)
        value = call(*slow_expression, first,
                     {value,
                      call(*slow_expression, add, {param(*slow_expression, 1), call(*slow_expression, one, {})})});
    slow_expression->root = value;
    const definition_t slow = definitions.make_definition("slow", slow_expression);

    const traced_cut traced = reader.read_cut(cut{.expression = e.get(), .root = root, .frontier = {x}});
    EXPECT_FALSE(candidate_fitting.fit_candidate(traced, slow).has_value());
    EXPECT_EQ(e->nodes.size(), 3u);
    expect_trace_is_fresh();
}

TEST_F(CutReplacerIntegrationTest, ACandidateMaySpendExactlyTheSlackAndTheFreedSteps) {
    // model(x) = x + 1 has 60 - 3 = 57 steps of slack and frees 2; the candidate below spends 59 with its call.
    const expression_t e = make_expression({int_type});
    const node_id x = param(*e, 0);
    const node_id root = call(*e, add, {x, call(*e, one, {})});
    e->root = root;
    trace_model(e, 1);

    // exact(a, b) = a + 1 wrapped in 18 first(_, b + 1) and one first(_, one): 1 + 2 + 18 * 3 + 2 = 59.
    const expression_t exact_expression = make_expression({int_type, int_type});
    node_id value = call(*exact_expression, add, {param(*exact_expression, 0), call(*exact_expression, one, {})});
    for (size_t count = 0; count < 18; ++count)
        value = call(*exact_expression, first,
                     {value,
                      call(*exact_expression, add, {param(*exact_expression, 1), call(*exact_expression, one, {})})});
    exact_expression->root = call(*exact_expression, first, {value, call(*exact_expression, one, {})});
    const definition_t exact = definitions.make_definition("exact", exact_expression);

    const traced_cut traced = reader.read_cut(cut{.expression = e.get(), .root = root, .frontier = {x}});
    std::optional<replacement> fitted = candidate_fitting.fit_candidate(traced, exact);
    ASSERT_TRUE(fitted.has_value());
    sut.replace_cut(std::move(fitted.value()));
    EXPECT_EQ(slack_sum(), 0u);
    expect_trace_is_fresh();

    // One step more is now refused: the call of exact, cut down to its children, offered first(exact(a, b), b).
    const node_id placed = e->root;
    const expression_t wrapper_expression = make_expression({int_type, int_type});
    wrapper_expression->root = call(
        *wrapper_expression, first,
        {call(*wrapper_expression, exact, {param(*wrapper_expression, 0), param(*wrapper_expression, 1)}),
         param(*wrapper_expression, 1)});
    const definition_t wrapper = definitions.make_definition("wrapper", wrapper_expression);
    const std::vector<node_id> children = std::get<node::call>(e->nodes.at(placed).content).children;
    const traced_cut again = reader.read_cut(cut{.expression = e.get(), .root = placed, .frontier = children});
    EXPECT_FALSE(again.region.reads_arguments);
    EXPECT_FALSE(candidate_fitting.fit_candidate(again, wrapper).has_value());
    expect_trace_is_fresh();
}

TEST_F(CutReplacerIntegrationTest, ACutWhoseOutputIsAFunctionIsNeverReplaced) {
    // model(x) = apply(increment, x); the reference is cut, and offered itself.
    const expression_t increment_expression = make_expression({int_type});
    increment_expression->root =
        call(*increment_expression, add, {param(*increment_expression, 0), call(*increment_expression, one, {})});
    const definition_t increment = definitions.make_definition("increment", increment_expression);
    const expression_t e = make_expression({int_type});
    const node_id named = reference(*e, increment);
    e->root = call(*e, apply, {named, param(*e, 0)});
    trace_model(e, 1);

    const expression_t candidate_expression = make_expression({int_type});
    candidate_expression->root = reference(*candidate_expression, increment);
    const definition_t candidate = definitions.make_definition("candidate", candidate_expression);
    const traced_cut traced = reader.read_cut(cut{.expression = e.get(), .root = named, .frontier = {}});
    EXPECT_EQ(traced.signature.return_type, unary_type);
    EXPECT_FALSE(candidate_fitting.fit_candidate(traced, candidate).has_value());
    expect_trace_is_fresh();
}

TEST_F(CutReplacerIntegrationTest, ACandidateThatReachesTheCutsExpressionIsRefused) {
    // model(x) = increment(x); a cut inside increment is offered a candidate that calls something that calls
    // increment.
    const expression_t increment_expression = make_expression({int_type});
    const node_id y = param(*increment_expression, 0);
    const node_id sum = call(*increment_expression, add, {y, call(*increment_expression, one, {})});
    increment_expression->root = sum;
    const definition_t increment = definitions.make_definition("increment", increment_expression);
    const expression_t e = make_expression({int_type});
    e->root = call(*e, increment, {param(*e, 0)});
    trace_model(e, 1);

    const expression_t middle_expression = make_expression({int_type});
    middle_expression->root = call(*middle_expression, increment, {param(*middle_expression, 0)});
    const definition_t middle = definitions.make_definition("middle", middle_expression);
    const expression_t candidate_expression = make_expression({int_type, int_type});
    candidate_expression->root = call(*candidate_expression, middle, {param(*candidate_expression, 0)});
    const definition_t candidate = definitions.make_definition("candidate", candidate_expression);

    const traced_cut traced =
        reader.read_cut(cut{.expression = increment_expression.get(), .root = sum, .frontier = {y}});
    EXPECT_FALSE(candidate_fitting.fit_candidate(traced, candidate).has_value());
    EXPECT_EQ(increment_expression->nodes.size(), 3u);
    expect_trace_is_fresh();
}

TEST_F(CutReplacerIntegrationTest, ACutInAHelperIsReplacedInEveryEvaluationOfTheHelper) {
    // model(x) = increment(increment(x)); increment(y) = y + 1 becomes candidate(y, y) = y + 1.
    const expression_t increment_expression = make_expression({int_type});
    const node_id y = param(*increment_expression, 0);
    const node_id sum = call(*increment_expression, add, {y, call(*increment_expression, one, {})});
    increment_expression->root = sum;
    const definition_t increment = definitions.make_definition("increment", increment_expression);
    const expression_t e = make_expression({int_type});
    e->root = call(*e, increment, {call(*e, increment, {param(*e, 0)})});
    trace_model(e, 2);

    const expression_t candidate_expression = make_expression({int_type, int_type});
    candidate_expression->root =
        call(*candidate_expression, add, {param(*candidate_expression, 1), call(*candidate_expression, one, {})});
    const definition_t candidate = definitions.make_definition("candidate", candidate_expression);

    const traced_cut traced =
        reader.read_cut(cut{.expression = increment_expression.get(), .root = sum, .frontier = {y}});
    ASSERT_EQ(traced.rows.size(), 6u);
    std::optional<replacement> fitted = candidate_fitting.fit_candidate(traced, candidate);
    ASSERT_TRUE(fitted.has_value());
    const size_t slack_before = slack_sum();
    sut.replace_cut(std::move(fitted.value()));
    // Each of six rows frees two steps and spends three.
    EXPECT_EQ(slack_sum(), slack_before - 6);
    EXPECT_EQ(count_evaluations(increment_expression), 6u);
    EXPECT_EQ(count_evaluations(candidate_expression), 6u);
    expect_trace_is_fresh();
}

TEST_F(CutReplacerIntegrationTest, AnExpressionThatRunsInsideItselfIsReplacedAtEveryDepth) {
    // twice(f, x) = apply(f, apply(f, x)); bump(y) = twice(increment, y); model(x) = twice(bump, x) = x + 4.
    // twice runs inside twice, through the function it is handed. Its whole expression is cut and apply_twice stands
    // in, which runs twice again through bump.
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
    EXPECT_EQ(count_evaluations(twice_expression), 9u);

    const traced_cut traced = reader.read_cut(cut{.expression = twice_expression.get(), .root = outer, .frontier = {}});
    // Only the outermost evaluation under each trace record is kept by the replacement.
    ASSERT_EQ(traced.rows.size(), 3u);
    std::optional<replacement> fitted = candidate_fitting.fit_candidate(traced, apply_twice);
    ASSERT_TRUE(fitted.has_value());
    // Each outer row, then the two evaluations of twice its call made.
    EXPECT_EQ(fitted.value().rows.size(), 9u);
    sut.replace_cut(std::move(fitted.value()));

    EXPECT_EQ(count_evaluations(twice_expression), 9u);
    EXPECT_EQ(twice_expression->nodes.size(), 3u);
    expect_trace_is_fresh();
}

TEST_F(CutReplacerIntegrationTest, ARefusedCandidateForAnExpressionThatRunsInsideItselfChangesNothing) {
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

    // apply agrees with twice on no row, but only after it ran bump, which ran twice.
    const traced_cut traced = reader.read_cut(cut{.expression = twice_expression.get(), .root = outer, .frontier = {}});
    EXPECT_FALSE(candidate_fitting.fit_candidate(traced, apply).has_value());
    EXPECT_EQ(count_evaluations(twice_expression), 9u);
    EXPECT_EQ(twice_expression->nodes.size(), 5u);
    expect_trace_is_fresh();
}

TEST_F(CutReplacerIntegrationTest, ACandidateThatFitsOnlyOnceTheEvaluationsItRanAreRefundedIsRefused) {
    // The model above spends 24 steps. padded(f, x) is apply_twice that also calls one three times when it applies
    // bump: on the outer row it spends 21 + 3 of the 22 freed, and the 8 freed by each evaluation of twice it ran
    // come back only after; each of those rows then spends 7.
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
    const definition_t padded = primitives.make_primitive(
        "padded", applying_type, [this, &bump](record& owner, size_t& remaining_steps, const std::any* arguments) {
            const function_value applied = std::any_cast<function_value>(arguments[0]);
            const std::any once = applier.apply_function(applied, owner, remaining_steps, {arguments[1]});
            const std::any output = applier.apply_function(applied, owner, remaining_steps, {once});
            const size_t padding = applied.definition == bump ? 3 : 0;
            for (size_t count = 0; count < padding; ++count)
                one->callable(owner, remaining_steps, nullptr);
            return output;
        });

    // With one step of slack, the whole replacement would fit (24 - 22 + 24 - 2 * 8 + 2 * 7 = 24), the outer row
    // alone would not.
    step_budget = 25;
    trace_model(e, 4);
    ASSERT_EQ(slack_sum(), 3u);
    const traced_cut traced = reader.read_cut(cut{.expression = twice_expression.get(), .root = outer, .frontier = {}});
    EXPECT_FALSE(candidate_fitting.fit_candidate(traced, padded).has_value());
    expect_trace_is_fresh();

    // With two, it fits, and the replacement spends what it freed.
    step_budget = 26;
    trace_model(e, 4);
    std::optional<replacement> fitted = candidate_fitting.fit_candidate(
        reader.read_cut(cut{.expression = twice_expression.get(), .root = outer, .frontier = {}}), padded);
    ASSERT_TRUE(fitted.has_value());
    sut.replace_cut(std::move(fitted.value()));
    EXPECT_EQ(slack_sum(), 3 * 2u);
    expect_trace_is_fresh();
}

TEST_F(CutReplacerIntegrationTest, ReplacementsChain) {
    // model(x) = ((x + 1) + 1) + 1. First the inner two adds become a + 2, then the whole becomes a + 3.
    const definition_t three = primitives.make_primitive(
        "three", constant_type, [](record&, size_t&, const std::any*) { return std::any(3); });
    const expression_t e = make_expression({int_type});
    const node_id x = param(*e, 0);
    const node_id middle = call(*e, add, {call(*e, add, {x, call(*e, one, {})}), call(*e, one, {})});
    e->root = call(*e, add, {middle, call(*e, one, {})});
    trace_model(e, 3);

    const expression_t plus_two_expression = make_expression({int_type, int_type});
    plus_two_expression->root =
        call(*plus_two_expression, add, {param(*plus_two_expression, 0), call(*plus_two_expression, two, {})});
    definition_t plus_two = definitions.make_definition("plus_two", plus_two_expression);
    std::optional<replacement> first_fitted = candidate_fitting.fit_candidate(
        reader.read_cut(cut{.expression = e.get(), .root = middle, .frontier = {x}}), plus_two);
    ASSERT_TRUE(first_fitted.has_value());
    sut.replace_cut(std::move(first_fitted.value()));
    expect_trace_is_fresh();

    const expression_t plus_three_expression = make_expression({int_type, int_type});
    plus_three_expression->root =
        call(*plus_three_expression, add, {param(*plus_three_expression, 0), call(*plus_three_expression, three, {})});
    const definition_t plus_three = definitions.make_definition("plus_three", plus_three_expression);
    std::optional<replacement> second_fitted = candidate_fitting.fit_candidate(
        reader.read_cut(cut{.expression = e.get(), .root = e->root, .frontier = {x}}), plus_three);
    ASSERT_TRUE(second_fitted.has_value());
    sut.replace_cut(std::move(second_fitted.value()));
    expect_trace_is_fresh();

    // The first candidate is named by nothing now: neither the syntax nor the trace keeps it.
    EXPECT_EQ(count_evaluations(plus_two_expression), 0u);
    EXPECT_EQ(e->nodes.size(), 3u);
    const std::weak_ptr<const function_definition> watched = plus_two;
    plus_two.reset();
    EXPECT_TRUE(watched.expired());
}

TEST_F(CutReplacerIntegrationTest, RowsOfOneTraceRecordShareWhatTheCutFreesWhicheverIsFittedFirst) {
    // relay(f, x) = apply(f, x); model(x) = first(relay(slow, x), relay(increment, x)) takes its whole budget of 21.
    // The apply is cut. It frees 13 steps in one row and 4 in the other; the candidate takes 5 in each, so one row
    // alone takes more than it frees and only the two together fit.
    step_budget = 21;
    const expression_t increment_expression = make_expression({int_type});
    increment_expression->root =
        call(*increment_expression, add, {param(*increment_expression, 0), call(*increment_expression, one, {})});
    const definition_t increment = definitions.make_definition("increment", increment_expression);
    const expression_t slow_expression = make_expression({int_type});
    node_id value = call(*slow_expression, add, {param(*slow_expression, 0), call(*slow_expression, one, {})});
    for (size_t count = 0; count < 3; ++count)
        value = call(*slow_expression, first,
                     {value,
                      call(*slow_expression, add, {param(*slow_expression, 0), call(*slow_expression, one, {})})});
    slow_expression->root = value;
    const definition_t slow = definitions.make_definition("slow", slow_expression);
    const expression_t relay_expression = make_expression({unary_type, int_type});
    const node_id relayed_function = param(*relay_expression, 0);
    const node_id relayed_value = param(*relay_expression, 1);
    const node_id applied = call(*relay_expression, apply, {relayed_function, relayed_value});
    relay_expression->root = applied;
    const definition_t relay = definitions.make_definition("relay", relay_expression);
    const expression_t e = make_expression({int_type});
    e->root = call(*e, first, {call(*e, relay, {reference(*e, slow), param(*e, 0)}),
                               call(*e, relay, {reference(*e, increment), param(*e, 0)})});
    trace_model(e, 1);
    ASSERT_EQ(slack_sum(), 0u);

    // candidate(f, x) = first(x + 1, one): 5 steps with its call.
    const expression_t candidate_expression = make_expression({unary_type, int_type});
    candidate_expression->root = call(
        *candidate_expression, first,
        {call(*candidate_expression, add, {param(*candidate_expression, 1), call(*candidate_expression, one, {})}),
         call(*candidate_expression, one, {})});
    const definition_t candidate = definitions.make_definition("candidate", candidate_expression);
    const traced_cut traced = reader.read_cut(
        cut{.expression = relay_expression.get(), .root = applied, .frontier = {relayed_function, relayed_value}});
    ASSERT_EQ(traced.rows.size(), 6u);
    EXPECT_EQ(traced.rows[0].interior_steps, 13u);
    EXPECT_EQ(traced.rows[1].interior_steps, 4u);
    std::optional<replacement> fitted = candidate_fitting.fit_candidate(traced, candidate);
    ASSERT_TRUE(fitted.has_value());
    sut.replace_cut(std::move(fitted.value()));
    EXPECT_EQ(slack_sum(), 3 * 7u);
    expect_trace_is_fresh();
}

TEST_F(CutReplacerIntegrationTest, ACandidateOneStepOverWhatATraceRecordsRowsFreeTogetherIsRefused) {
    // The same model with a budget of 21; a candidate of 9 steps a row takes 18 where 17 are freed.
    step_budget = 21;
    const expression_t increment_expression = make_expression({int_type});
    increment_expression->root =
        call(*increment_expression, add, {param(*increment_expression, 0), call(*increment_expression, one, {})});
    const definition_t increment = definitions.make_definition("increment", increment_expression);
    const expression_t slow_expression = make_expression({int_type});
    node_id value = call(*slow_expression, add, {param(*slow_expression, 0), call(*slow_expression, one, {})});
    for (size_t count = 0; count < 3; ++count)
        value = call(*slow_expression, first,
                     {value,
                      call(*slow_expression, add, {param(*slow_expression, 0), call(*slow_expression, one, {})})});
    slow_expression->root = value;
    const definition_t slow = definitions.make_definition("slow", slow_expression);
    const expression_t relay_expression = make_expression({unary_type, int_type});
    const node_id relayed_function = param(*relay_expression, 0);
    const node_id relayed_value = param(*relay_expression, 1);
    const node_id applied = call(*relay_expression, apply, {relayed_function, relayed_value});
    relay_expression->root = applied;
    const definition_t relay = definitions.make_definition("relay", relay_expression);
    const expression_t e = make_expression({int_type});
    e->root = call(*e, first, {call(*e, relay, {reference(*e, slow), param(*e, 0)}),
                               call(*e, relay, {reference(*e, increment), param(*e, 0)})});
    trace_model(e, 1);

    // candidate(f, x) = first(first(first(x + 1, one), one), one): 9 steps with its call.
    const expression_t candidate_expression = make_expression({unary_type, int_type});
    node_id result =
        call(*candidate_expression, add, {param(*candidate_expression, 1), call(*candidate_expression, one, {})});
    for (size_t count = 0; count < 3; ++count)
        result = call(*candidate_expression, first, {result, call(*candidate_expression, one, {})});
    candidate_expression->root = result;
    const definition_t candidate = definitions.make_definition("candidate", candidate_expression);
    EXPECT_FALSE(candidate_fitting
                     .fit_candidate(reader.read_cut(cut{.expression = relay_expression.get(),
                                                        .root = applied,
                                                        .frontier = {relayed_function, relayed_value}}),
                                    candidate)
                     .has_value());
    expect_trace_is_fresh();
}
