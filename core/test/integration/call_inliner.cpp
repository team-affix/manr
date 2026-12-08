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
#include "infrastructure/record_inliner.hpp"
#include "infrastructure/record_replacer.hpp"
#include "infrastructure/region_finder.hpp"
#include "infrastructure/row_reader.hpp"
#include "infrastructure/signature_finder.hpp"
#include "infrastructure/slack_finder.hpp"
#include "infrastructure/step_counter.hpp"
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
using syntax_inliner_t = syntax_inliner<id_maker, node_replacer>;
using call_inliner_t = call_inliner<syntax_inliner_t, trace, evaluation_finder, record_inliner>;

// Inlining a call with every real component, alone and after a replacement. Declared in dependency order.
struct CallInlinerIntegrationTest : public ::testing::Test {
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
    call_inliner_t sut{syntax_inlining, kept, evaluations, record_inlining};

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

TEST_F(CallInlinerIntegrationTest, ACallToAnExpressionIsReplacedByItsSyntaxAndRecords) {
    // model(x) = increment(x) + 1; increment(y) = y + 1.
    const expression_t increment_expression = make_expression({int_type});
    increment_expression->root =
        call(*increment_expression, add, {param(*increment_expression, 0), call(*increment_expression, one, {})});
    const definition_t increment = definitions.make_definition("increment", increment_expression);
    const expression_t e = make_expression({int_type});
    const node_id x = param(*e, 0);
    const node_id called = call(*e, increment, {x});
    e->root = call(*e, add, {called, call(*e, one, {})});
    trace_model(e, 2);
    const size_t slack_before = slack_sum();

    EXPECT_TRUE(sut.try_inline_call(*e, called));
    // add(add(x, one), one): the call is gone and x is the inner add's own child.
    EXPECT_EQ(e->nodes.size(), 5u);
    EXPECT_FALSE(e->nodes.contains(called));
    const node::call& outer = std::get<node::call>(e->nodes.at(e->root).content);
    const node::call& inner = std::get<node::call>(e->nodes.at(outer.children.front()).content);
    EXPECT_EQ(inner.definition, add);
    EXPECT_EQ(inner.children.front(), x);
    EXPECT_EQ(increment_expression->nodes.size(), 3u);
    EXPECT_EQ(slack_sum(), slack_before + 3);
    EXPECT_EQ(count_evaluations(increment_expression), 0u);
    expect_trace_is_fresh();
}

TEST_F(CallInlinerIntegrationTest, ACallToAPrimitiveIsNotInlined) {
    const expression_t e = make_expression({int_type});
    const node_id root = call(*e, add, {param(*e, 0), call(*e, one, {})});
    e->root = root;
    trace_model(e, 1);
    const expression before = *e;
    EXPECT_FALSE(sut.try_inline_call(*e, root));
    EXPECT_EQ(*e, before);
    expect_trace_is_fresh();
}

TEST_F(CallInlinerIntegrationTest, AnArgumentNoParamReadsIsErasedWithWhatItSpent) {
    // model(x) = ignore(increment(x), x); ignore(a, b) = b + 1 never reads a.
    const expression_t increment_expression = make_expression({int_type});
    increment_expression->root =
        call(*increment_expression, add, {param(*increment_expression, 0), call(*increment_expression, one, {})});
    const definition_t increment = definitions.make_definition("increment", increment_expression);
    const expression_t ignore_expression = make_expression({int_type, int_type});
    ignore_expression->root =
        call(*ignore_expression, add, {param(*ignore_expression, 1), call(*ignore_expression, one, {})});
    const definition_t ignore = definitions.make_definition("ignore", ignore_expression);
    const expression_t e = make_expression({int_type});
    const node_id called = call(*e, ignore, {call(*e, increment, {param(*e, 0)}), param(*e, 0)});
    e->root = called;
    trace_model(e, 1);
    const size_t slack_before = slack_sum();

    EXPECT_TRUE(sut.try_inline_call(*e, called));
    EXPECT_EQ(e->nodes.size(), 3u);
    // The call of ignore, and the unread argument: the call of increment and its two calls.
    EXPECT_EQ(slack_sum(), slack_before + 3 * 4);
    EXPECT_EQ(count_evaluations(increment_expression), 0u);
    expect_trace_is_fresh();
}

TEST_F(CallInlinerIntegrationTest, AParamReadTwiceIsInlinedWhenItsArgumentIsAParam) {
    // model(x) = first(x, double(x)); double(a) = a + a.
    const expression_t double_expression = make_expression({int_type});
    double_expression->root =
        call(*double_expression, add, {param(*double_expression, 0), param(*double_expression, 0)});
    const definition_t doubled = definitions.make_definition("double", double_expression);
    const expression_t e = make_expression({int_type});
    const node_id called = call(*e, doubled, {param(*e, 0)});
    e->root = call(*e, first, {param(*e, 0), called});
    trace_model(e, 0);

    EXPECT_TRUE(sut.try_inline_call(*e, called));
    // first(x, add(x', x'')): the argument and one copy of it.
    EXPECT_EQ(e->nodes.size(), 5u);
    expect_trace_is_fresh();
}

TEST_F(CallInlinerIntegrationTest, AParamReadTwiceIsNotInlinedWhenItsArgumentIsAComputation) {
    // model(x) = first(x, double(x + 1)) would compute x + 1 twice.
    const expression_t double_expression = make_expression({int_type});
    double_expression->root =
        call(*double_expression, add, {param(*double_expression, 0), param(*double_expression, 0)});
    const definition_t doubled = definitions.make_definition("double", double_expression);
    const expression_t e = make_expression({int_type});
    const node_id called = call(*e, doubled, {call(*e, add, {param(*e, 0), call(*e, one, {})})});
    e->root = call(*e, first, {param(*e, 0), called});
    trace_model(e, 0);
    const expression before = *e;

    EXPECT_FALSE(sut.try_inline_call(*e, called));
    EXPECT_EQ(*e, before);
    expect_trace_is_fresh();
}

TEST_F(CallInlinerIntegrationTest, AnExpressionThatIsOnlyAParamInlinesToItsArgument) {
    // model(x) = identity(x + 1).
    const expression_t identity_expression = make_expression({int_type});
    identity_expression->root = param(*identity_expression, 0);
    const definition_t identity = definitions.make_definition("identity", identity_expression);
    const expression_t e = make_expression({int_type});
    const node_id sum = call(*e, add, {param(*e, 0), call(*e, one, {})});
    const node_id called = call(*e, identity, {sum});
    e->root = called;
    trace_model(e, 1);

    EXPECT_TRUE(sut.try_inline_call(*e, called));
    EXPECT_EQ(e->root, sum);
    EXPECT_EQ(e->nodes.size(), 3u);
    expect_trace_is_fresh();
}

TEST_F(CallInlinerIntegrationTest, ACalleeCalledElsewhereStaysAndKeepsItsOtherEvaluations) {
    // model(x) = increment(increment(x)); only the outer call is inlined, then the inner one.
    const expression_t increment_expression = make_expression({int_type});
    increment_expression->root =
        call(*increment_expression, add, {param(*increment_expression, 0), call(*increment_expression, one, {})});
    const definition_t increment = definitions.make_definition("increment", increment_expression);
    const expression_t e = make_expression({int_type});
    const node_id outer = call(*e, increment, {call(*e, increment, {param(*e, 0)})});
    e->root = outer;
    trace_model(e, 2);

    EXPECT_TRUE(sut.try_inline_call(*e, outer));
    EXPECT_EQ(count_evaluations(increment_expression), 3u);
    EXPECT_EQ(increment_expression->nodes.size(), 3u);
    expect_trace_is_fresh();
    const node_id inner = std::get<node::call>(e->nodes.at(e->root).content).children.front();
    EXPECT_TRUE(sut.try_inline_call(*e, inner));
    EXPECT_EQ(count_evaluations(increment_expression), 0u);
    EXPECT_EQ(e->nodes.size(), 5u);
    expect_trace_is_fresh();
}

TEST_F(CallInlinerIntegrationTest, ACallInsideAHelperIsInlinedInEveryEvaluationOfTheHelper) {
    // model(x) = bump(bump(x)); bump(y) = increment(y); the call in bump is inlined.
    const expression_t increment_expression = make_expression({int_type});
    increment_expression->root =
        call(*increment_expression, add, {param(*increment_expression, 0), call(*increment_expression, one, {})});
    const definition_t increment = definitions.make_definition("increment", increment_expression);
    const expression_t bump_expression = make_expression({int_type});
    const node_id called = call(*bump_expression, increment, {param(*bump_expression, 0)});
    bump_expression->root = called;
    const definition_t bump = definitions.make_definition("bump", bump_expression);
    const expression_t e = make_expression({int_type});
    e->root = call(*e, bump, {call(*e, bump, {param(*e, 0)})});
    trace_model(e, 2);
    const size_t slack_before = slack_sum();

    EXPECT_TRUE(sut.try_inline_call(*bump_expression, called));
    EXPECT_EQ(count_evaluations(bump_expression), 6u);
    EXPECT_EQ(count_evaluations(increment_expression), 0u);
    EXPECT_EQ(slack_sum(), slack_before + 6);
    expect_trace_is_fresh();
}

TEST_F(CallInlinerIntegrationTest, ACallThatAppliesAFunctionKeepsTheEvaluationsItMadeWhenInlined) {
    // model(x) = wrap(x); wrap(y) = apply_twice(increment, y): the evaluations of increment move up with their
    // record.
    const expression_t increment_expression = make_expression({int_type});
    increment_expression->root =
        call(*increment_expression, add, {param(*increment_expression, 0), call(*increment_expression, one, {})});
    const definition_t increment = definitions.make_definition("increment", increment_expression);
    const expression_t wrap_expression = make_expression({int_type});
    wrap_expression->root =
        call(*wrap_expression, apply_twice, {reference(*wrap_expression, increment), param(*wrap_expression, 0)});
    const definition_t wrap = definitions.make_definition("wrap", wrap_expression);
    const expression_t e = make_expression({int_type});
    const node_id called = call(*e, wrap, {param(*e, 0)});
    e->root = called;
    trace_model(e, 2);

    EXPECT_TRUE(sut.try_inline_call(*e, called));
    EXPECT_EQ(count_evaluations(increment_expression), 6u);
    EXPECT_EQ(count_evaluations(wrap_expression), 0u);
    expect_trace_is_fresh();
}

TEST_F(CallInlinerIntegrationTest, AReplacementThenAnInlineLeavesTheCandidatesSyntaxInPlaceOfTheCut) {
    // model(x) = (x + 1) + 1; the whole expression becomes candidate(x, x) with candidate(a, b) = a + 2, then
    // a + 2 itself.
    const expression_t e = make_expression({int_type});
    const node_id x = param(*e, 0);
    const node_id root = call(*e, add, {call(*e, add, {x, call(*e, one, {})}), call(*e, one, {})});
    e->root = root;
    trace_model(e, 2);

    const expression_t candidate_expression = make_expression({int_type, int_type});
    candidate_expression->root =
        call(*candidate_expression, add, {param(*candidate_expression, 0), call(*candidate_expression, two, {})});
    definition_t candidate = definitions.make_definition("candidate", candidate_expression);
    std::optional<replacement> fitted = candidate_fitting.fit_candidate(
        reader.read_cut(cut{.expression = e.get(), .root = root, .frontier = {x}}), candidate);
    ASSERT_TRUE(fitted.has_value());
    replacer.replace_cut(std::move(fitted.value()));
    const std::weak_ptr<const function_definition> watched = candidate;
    candidate.reset();

    EXPECT_TRUE(sut.try_inline_call(*e, e->root));
    // add(x, two): the unread param the replacement put in is gone, and so is the candidate.
    EXPECT_EQ(e->nodes.size(), 3u);
    const node::call& sum = std::get<node::call>(e->nodes.at(e->root).content);
    EXPECT_EQ(sum.definition, add);
    EXPECT_EQ(sum.children.front(), x);
    EXPECT_TRUE(watched.expired());
    EXPECT_EQ(slack_sum(), 3 * (step_budget - 3));
    expect_trace_is_fresh();
}

TEST_F(CallInlinerIntegrationTest, ACandidateThatReadsAnArgumentTwiceIsInlinedAfterItsReplacement) {
    // model(x) = first(x, x + x); x + x with no frontier becomes candidate(x) = x + x, then is inlined.
    const expression_t e = make_expression({int_type});
    const node_id doubled = call(*e, add, {param(*e, 0), param(*e, 0)});
    e->root = call(*e, first, {param(*e, 0), doubled});
    trace_model(e, 0);

    const expression_t candidate_expression = make_expression({int_type});
    candidate_expression->root =
        call(*candidate_expression, add, {param(*candidate_expression, 0), param(*candidate_expression, 0)});
    const definition_t candidate = definitions.make_definition("candidate", candidate_expression);
    std::optional<replacement> fitted = candidate_fitting.fit_candidate(
        reader.read_cut(cut{.expression = e.get(), .root = doubled, .frontier = {}}), candidate);
    ASSERT_TRUE(fitted.has_value());
    replacer.replace_cut(std::move(fitted.value()));
    expect_trace_is_fresh();
    const node_id placed = std::get<node::call>(e->nodes.at(e->root).content).children.back();
    EXPECT_TRUE(sut.try_inline_call(*e, placed));
    EXPECT_EQ(e->nodes.size(), 5u);
    expect_trace_is_fresh();
}

TEST_F(CallInlinerIntegrationTest, AnExpressionThatRunsInsideItselfIsInlinedAtEveryDepth) {
    // twice(f, x) = step(f, step(f, x)); step(g, y) = apply(g, y); bump(y) = twice(increment, y);
    // model(x) = twice(bump, x). The calls of step in twice are inlined; twice runs inside twice.
    const expression_t increment_expression = make_expression({int_type});
    increment_expression->root =
        call(*increment_expression, add, {param(*increment_expression, 0), call(*increment_expression, one, {})});
    const definition_t increment = definitions.make_definition("increment", increment_expression);
    const expression_t step_expression = make_expression({unary_type, int_type});
    step_expression->root = call(*step_expression, apply, {param(*step_expression, 0), param(*step_expression, 1)});
    const definition_t step = definitions.make_definition("step", step_expression);
    const expression_t twice_expression = make_expression({unary_type, int_type});
    const node_id inner = call(*twice_expression, step, {param(*twice_expression, 0), param(*twice_expression, 1)});
    const node_id outer = call(*twice_expression, step, {param(*twice_expression, 0), inner});
    twice_expression->root = outer;
    const definition_t twice = definitions.make_definition("twice", twice_expression);
    const expression_t bump_expression = make_expression({int_type});
    bump_expression->root =
        call(*bump_expression, twice, {reference(*bump_expression, increment), param(*bump_expression, 0)});
    const definition_t bump = definitions.make_definition("bump", bump_expression);
    const expression_t e = make_expression({int_type});
    e->root = call(*e, twice, {reference(*e, bump), param(*e, 0)});
    trace_model(e, 4);
    ASSERT_EQ(count_evaluations(step_expression), 18u);
    const size_t slack_before = slack_sum();

    EXPECT_TRUE(sut.try_inline_call(*twice_expression, outer));
    EXPECT_EQ(count_evaluations(step_expression), 9u);
    expect_trace_is_fresh();
    EXPECT_TRUE(sut.try_inline_call(*twice_expression, inner));
    EXPECT_EQ(count_evaluations(step_expression), 0u);
    EXPECT_EQ(count_evaluations(twice_expression), 9u);
    // One step less for each of the 18 calls of step.
    EXPECT_EQ(slack_sum(), slack_before + 18);
    expect_trace_is_fresh();
}

TEST_F(CallInlinerIntegrationTest, AnEvaluationOfTheCallerMadeUnderAnUnreadArgumentGoesWithTheArgument) {
    // keep(a, b) = a + 1 never reads b. chain(f, x) = keep(x, apply(f, x)); wrap(y) = chain(increment, y);
    // model(x) = chain(wrap, x). Inlining keep in chain erases the apply, under which chain ran again.
    const expression_t increment_expression = make_expression({int_type});
    increment_expression->root =
        call(*increment_expression, add, {param(*increment_expression, 0), call(*increment_expression, one, {})});
    const definition_t increment = definitions.make_definition("increment", increment_expression);
    const expression_t keep_expression = make_expression({int_type, int_type});
    keep_expression->root = call(*keep_expression, add, {param(*keep_expression, 0), call(*keep_expression, one, {})});
    const definition_t keep = definitions.make_definition("keep", keep_expression);
    const expression_t chain_expression = make_expression({unary_type, int_type});
    const node_id applied = call(*chain_expression, apply, {param(*chain_expression, 0), param(*chain_expression, 1)});
    const node_id called = call(*chain_expression, keep, {param(*chain_expression, 1), applied});
    chain_expression->root = called;
    const definition_t chain = definitions.make_definition("chain", chain_expression);
    const expression_t wrap_expression = make_expression({int_type});
    wrap_expression->root =
        call(*wrap_expression, chain, {reference(*wrap_expression, increment), param(*wrap_expression, 0)});
    const definition_t wrap = definitions.make_definition("wrap", wrap_expression);
    const expression_t e = make_expression({int_type});
    e->root = call(*e, chain, {reference(*e, wrap), param(*e, 0)});
    trace_model(e, 1);
    ASSERT_EQ(count_evaluations(chain_expression), 6u);

    EXPECT_TRUE(sut.try_inline_call(*chain_expression, called));
    EXPECT_EQ(chain_expression->nodes.size(), 3u);
    EXPECT_EQ(count_evaluations(chain_expression), 3u);
    EXPECT_EQ(count_evaluations(wrap_expression), 0u);
    expect_trace_is_fresh();
}

TEST_F(CallInlinerIntegrationTest, ACallInAnExpressionTheModelDoesNotRunIsInlinedInItsSyntaxAlone) {
    const expression_t increment_expression = make_expression({int_type});
    increment_expression->root =
        call(*increment_expression, add, {param(*increment_expression, 0), call(*increment_expression, one, {})});
    const definition_t increment = definitions.make_definition("increment", increment_expression);
    const expression_t e = make_expression({int_type});
    e->root = call(*e, increment, {param(*e, 0)});
    trace_model(e, 1);
    const size_t slack_before = slack_sum();
    const expression_t spare = make_expression({int_type});
    const node_id called = call(*spare, increment, {param(*spare, 0)});
    spare->root = called;

    EXPECT_TRUE(sut.try_inline_call(*spare, called));
    EXPECT_EQ(spare->nodes.size(), 3u);
    EXPECT_EQ(count_evaluations(increment_expression), 3u);
    EXPECT_EQ(slack_sum(), slack_before);
    expect_trace_is_fresh();
}
