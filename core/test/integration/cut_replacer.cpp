#include <any>
#include <functional>
#include <memory>
#include <optional>
#include <typeindex>
#include <utility>
#include <vector>
#include <gtest/gtest.h>
#include "infrastructure/body_definition_maker.hpp"
#include "infrastructure/body_table.hpp"
#include "infrastructure/cut_reader.hpp"
#include "infrastructure/cut_record_replacer.hpp"
#include "infrastructure/cut_region_finder.hpp"
#include "infrastructure/cut_replacer.hpp"
#include "infrastructure/cut_row_reader.hpp"
#include "infrastructure/cut_signature_finder.hpp"
#include "infrastructure/cut_syntax_replacer.hpp"
#include "infrastructure/data_row_store.hpp"
#include "infrastructure/example_tracer.hpp"
#include "infrastructure/function_value_applier.hpp"
#include "infrastructure/invocation_accepter.hpp"
#include "infrastructure/invocation_registry.hpp"
#include "infrastructure/mention_detector.hpp"
#include "infrastructure/model_tracer.hpp"
#include "infrastructure/node_id_maker.hpp"
#include "infrastructure/node_type_finder.hpp"
#include "infrastructure/primitive_definition_maker.hpp"
#include "infrastructure/replacement_preparer.hpp"
#include "infrastructure/root_finder.hpp"
#include "infrastructure/slack_finder.hpp"
#include "infrastructure/step_propagator.hpp"
#include "infrastructure/survivor_finder.hpp"
#include "infrastructure/tracing_evaluator.hpp"
#include "infrastructure/type_pool.hpp"
#include "infrastructure/type_table.hpp"
#include "infrastructure/value_comparer.hpp"

namespace {

using owned_t = std::unique_ptr<invocation, invocation_releaser>;
using definition_t = std::shared_ptr<const function_definition>;
using body_t = std::shared_ptr<body>;
using evaluator_t = tracing_evaluator<invocation_registry>;
using body_definition_maker_t =
    body_definition_maker<evaluator_t, node_type_finder, type_pool, body_table, body_table>;
using value_comparer_t = value_comparer<type_table>;
using example_tracer_t = example_tracer<value_comparer_t>;
using invocation_accepter_t = invocation_accepter<invocation_registry>;
using slack_finder_t = slack_finder<data_row_store, data_row_store>;
using model_tracer_t = model_tracer<example_tracer_t, invocation_accepter_t, data_row_store, data_row_store>;
using cut_signature_finder_t = cut_signature_finder<node_type_finder>;
using cut_reader_t =
    cut_reader<cut_region_finder, cut_signature_finder_t, invocation_registry, survivor_finder, cut_row_reader>;
using mention_detector_t = mention_detector<body_table>;
using replacement_preparer_t =
    replacement_preparer<mention_detector_t, root_finder, slack_finder_t, example_tracer_t, invocation_registry,
                         survivor_finder, cut_row_reader>;
using step_propagator_t = step_propagator<data_row_store, data_row_store>;
using cut_syntax_replacer_t = cut_syntax_replacer<node_id_maker>;
using cut_replacer_t =
    cut_replacer<cut_syntax_replacer_t, cut_record_replacer, invocation_accepter_t, step_propagator_t>;

// Reading, preparing and writing a replacement with every real component. Declared in dependency order: what is
// destroyed last comes first.
struct CutReplacerIntegrationTest : public ::testing::Test {
    size_t step_budget = 60;

    type_pool types;
    type_table descriptors;
    body_table bodies;
    invocation_registry registry;
    data_row_store data_rows;
    node_id_maker ids;
    node_type_finder type_finder;
    function_value_applier applier;
    primitive_definition_maker primitives;
    evaluator_t evaluator{registry};
    body_definition_maker_t body_definitions{evaluator, type_finder, types, bodies, bodies};
    value_comparer_t comparer{descriptors};
    example_tracer_t tracer{comparer};
    invocation_accepter_t accepter{registry};
    slack_finder_t slacks{data_rows, data_rows};
    survivor_finder survivors;
    model_tracer_t model_tracer{tracer, accepter, data_rows, data_rows};
    cut_region_finder region_finder;
    cut_signature_finder_t signature_finder{type_finder};
    cut_row_reader row_reader;
    cut_reader_t reader{region_finder, signature_finder, registry, survivors, row_reader};
    mention_detector_t mentions{bodies};
    root_finder roots;
    replacement_preparer_t preparer{mentions, roots, slacks, tracer, registry, survivors, row_reader};
    step_propagator_t propagator{data_rows, data_rows};
    cut_syntax_replacer_t syntax_replacer{ids};
    cut_record_replacer record_replacer;
    cut_replacer_t sut{syntax_replacer, record_replacer, accepter, propagator};

    const type* int_type = types.intern(type{.content = std::type_index(typeid(int))});
    const type* constant_type = function_type({}, int_type);
    const type* unary_type = function_type({int_type}, int_type);
    const type* binary_type = function_type({int_type, int_type}, int_type);
    const type* applying_type = function_type({unary_type, int_type}, int_type);

    definition_t one = primitives.make_primitive_definition(
        "one", constant_type, [](record&, size_t&, const std::any*) { return std::any(1); });
    definition_t two = primitives.make_primitive_definition(
        "two", constant_type, [](record&, size_t&, const std::any*) { return std::any(2); });
    definition_t add = primitives.make_primitive_definition(
        "add", binary_type, [](record&, size_t&, const std::any* arguments) {
            return std::any(std::any_cast<int>(arguments[0]) + std::any_cast<int>(arguments[1]));
        });
    definition_t first = primitives.make_primitive_definition(
        "first", binary_type, [](record&, size_t&, const std::any* arguments) { return arguments[0]; });
    // apply(f, x) = f(x) and apply_twice(f, x) = f(f(x)): higher-order primitives.
    definition_t apply = primitives.make_primitive_definition(
        "apply", applying_type, [this](record& owner, size_t& remaining_steps, const std::any* arguments) {
            return applier.apply_function_value(std::any_cast<function_value>(arguments[0]), owner, remaining_steps,
                                                {arguments[1]});
        });
    definition_t apply_twice = primitives.make_primitive_definition(
        "apply_twice", applying_type, [this](record& owner, size_t& remaining_steps, const std::any* arguments) {
            const function_value applied = std::any_cast<function_value>(arguments[0]);
            const std::any once = applier.apply_function_value(applied, owner, remaining_steps, {arguments[1]});
            return applier.apply_function_value(applied, owner, remaining_steps, {once});
        });

    definition_t model;
    std::vector<example> examples{example{.inputs = {std::any(1)}, .output = {}},
                                  example{.inputs = {std::any(5)}, .output = {}},
                                  example{.inputs = {std::any(-3)}, .output = {}}};

    void SetUp() override {
        descriptors.insert(typeid(int), type_descriptor{
            .equals = [](const std::any& left, const std::any& right) {
                return std::any_cast<int>(left) == std::any_cast<int>(right);
            }});
    }

    const type* function_type(std::vector<const type*> parameter_types, const type* return_type) {
        return types.intern(type{.content = function_signature{.parameter_types = std::move(parameter_types),
                                                               .return_type = return_type}});
    }
    body_t make_body(std::vector<const type*> parameter_types) {
        return std::make_shared<body>(std::move(parameter_types));
    }
    node_id param(body& syntax, size_t index) {
        const node_id id = ids.make_node_id();
        syntax.insert_node(id, node{.content = node::param{.index = index}});
        return id;
    }
    node_id call(body& syntax, definition_t definition, std::vector<node_id> children) {
        const node_id id = ids.make_node_id();
        syntax.insert_node(id,
                           node{.content = node::call{.definition = std::move(definition),
                                                      .children = std::move(children)}});
        return id;
    }
    node_id reference(body& syntax, definition_t definition) {
        const node_id id = ids.make_node_id();
        syntax.insert_node(id, node{.content = node::reference{.definition = std::move(definition)}});
        return id;
    }
    // Makes the model, with outputs x + `offset`, and traces it on the examples.
    void trace_model(const body_t& syntax, int offset) {
        model = body_definitions.make_body_definition("model", syntax);
        for (example& seen : examples)
            seen.output = std::any_cast<int>(seen.inputs[0]) + offset;
        ASSERT_TRUE(model_tracer.try_trace_model(*model, examples, step_budget));
    }
    // The maintained trace must be what evaluating the model afresh gives: same outputs, steps, invocations, sites
    // and steps of the data row, a record for every node and no other; and nothing scratch may be left.
    void expect_trace_is_fresh() {
        const body* const syntax = bodies.get(model.get());
        const std::vector<invocation*> rows = registry.get_accepted_invocations(syntax);
        ASSERT_EQ(rows.size(), examples.size());
        for (invocation* const row : rows) {
            const example seen{.inputs = row->get_arguments(), .output = row->get_record(syntax->get_root()).output};
            size_t remaining_steps = step_budget;
            std::optional<record> fresh = tracer.try_trace(*model, seen, remaining_steps);
            ASSERT_TRUE(fresh.has_value());
            EXPECT_EQ(data_rows.get_steps(row), step_budget - remaining_steps);
            EXPECT_EQ(data_rows.get_steps(row), fresh.value().steps);
            EXPECT_EQ(row->get_site().caller, nullptr);
            expect_same(*row, *fresh.value().subcalls.front());
        }
        EXPECT_TRUE(registry.get_scratch_invocations(syntax).empty());
    }
    void expect_same(invocation& kept, invocation& fresh) {
        ASSERT_EQ(kept.get_callee(), fresh.get_callee());
        ASSERT_EQ(kept.get_records().size(), kept.get_callee()->get_nodes().size());
        ASSERT_EQ(kept.get_records().size(), fresh.get_records().size());
        for (const auto& [id, fresh_record] : fresh.get_records()) {
            ASSERT_TRUE(kept.get_records().contains(id));
            record& kept_record = kept.get_record(id);
            EXPECT_EQ(kept_record.steps, fresh_record.steps) << "node " << id;
            if (kept_record.output.type() == typeid(int))
                EXPECT_EQ(std::any_cast<int>(kept_record.output), std::any_cast<int>(fresh_record.output));
            ASSERT_EQ(kept_record.subcalls.size(), fresh_record.subcalls.size());
            for (size_t index = 0; index < kept_record.subcalls.size(); ++index) {
                EXPECT_EQ(kept_record.subcalls[index]->get_site(), (call_site{.caller = &kept, .node = id}));
                expect_same(*kept_record.subcalls[index], *fresh_record.subcalls[index]);
            }
        }
    }
    size_t slack_sum() {
        size_t sum = 0;
        for (invocation* const row : registry.get_accepted_invocations(bodies.get(model.get())))
            sum += slacks.find_slack(row);
        return sum;
    }
};

}

TEST_F(CutReplacerIntegrationTest, TheTracedModelIsFresh) {
    const body_t syntax = make_body({int_type});
    syntax->set_root(call(*syntax, add, {call(*syntax, add, {param(*syntax, 0), call(*syntax, one, {})}),
                                         call(*syntax, one, {})}));
    trace_model(syntax, 2);
    expect_trace_is_fresh();
    EXPECT_EQ(slack_sum(), 3 * (step_budget - 5));
}

TEST_F(CutReplacerIntegrationTest, ACutIsReplacedByACallToACandidateThatAgrees) {
    // model(x) = (x + 1) + 1; the whole body is cut, keeping x as an edge; candidate(a, b) = a + 2.
    const body_t syntax = make_body({int_type});
    const node_id x = param(*syntax, 0);
    const node_id root = call(*syntax, add, {call(*syntax, add, {x, call(*syntax, one, {})}), call(*syntax, one, {})});
    syntax->set_root(root);
    trace_model(syntax, 2);

    const body_t candidate_syntax = make_body({int_type, int_type});
    candidate_syntax->set_root(call(*candidate_syntax, add,
                                    {param(*candidate_syntax, 0), call(*candidate_syntax, two, {})}));
    const definition_t candidate = body_definitions.make_body_definition("candidate", candidate_syntax);

    const cut_trace trace = reader.read_cut(cut{.body = syntax.get(), .root = root, .frontier = {x}});
    EXPECT_EQ(trace.signature, std::get<function_signature>(binary_type->content));
    ASSERT_EQ(trace.rows.size(), 3u);
    EXPECT_EQ(trace.rows[0].freed_steps, 4u);
    std::optional<cut_replacement> prepared = preparer.try_prepare(trace, candidate);
    ASSERT_TRUE(prepared.has_value());
    const size_t slack_before = slack_sum();
    sut.replace_cut(std::move(prepared.value()));

    // model(x) = candidate(x, x): the call, the edge and the new param.
    EXPECT_EQ(syntax->get_nodes().size(), 3u);
    const node::call& planted = std::get<node::call>(syntax->get_node(syntax->get_root()).content);
    EXPECT_EQ(planted.definition, candidate);
    EXPECT_EQ(planted.children.front(), x);
    expect_trace_is_fresh();
    // Four steps freed and three spent (the call, add, two) in each of three rows.
    EXPECT_EQ(slack_sum(), slack_before + 3);
    EXPECT_EQ(registry.get_accepted_invocations(candidate_syntax.get()).size(), 3u);
}

TEST_F(CutReplacerIntegrationTest, ACandidateThatDisagreesOnOneRowIsRefusedAndLeavesNothing) {
    const body_t syntax = make_body({int_type});
    const node_id x = param(*syntax, 0);
    const node_id root = call(*syntax, add, {call(*syntax, add, {x, call(*syntax, one, {})}), call(*syntax, one, {})});
    syntax->set_root(root);
    trace_model(syntax, 2);

    // candidate(a, b) = a + a agrees only where x is 2, which no row has; first(two, a) would agree nowhere either.
    const body_t candidate_syntax = make_body({int_type, int_type});
    candidate_syntax->set_root(call(*candidate_syntax, add,
                                    {param(*candidate_syntax, 0), param(*candidate_syntax, 0)}));
    const definition_t candidate = body_definitions.make_body_definition("candidate", candidate_syntax);

    const cut_trace trace = reader.read_cut(cut{.body = syntax.get(), .root = root, .frontier = {x}});
    EXPECT_FALSE(preparer.try_prepare(trace, candidate).has_value());
    EXPECT_TRUE(registry.get_scratch_invocations(candidate_syntax.get()).empty());
    EXPECT_EQ(syntax->get_nodes().size(), 5u);
    expect_trace_is_fresh();
}

TEST_F(CutReplacerIntegrationTest, ACandidateThatAgreesOnlyOnTheSeenInputsIsAccepted) {
    // model(x) = x + 1 on one example.
    examples.resize(1);
    const body_t syntax = make_body({int_type});
    const node_id sum = call(*syntax, add, {param(*syntax, 0), call(*syntax, one, {})});
    syntax->set_root(sum);
    trace_model(syntax, 1);

    // The one row has x = 1 and gives 2: candidate(a) = two() agrees there and nowhere else.
    const body_t candidate_syntax = make_body({int_type});
    candidate_syntax->set_root(call(*candidate_syntax, two, {}));
    const definition_t candidate = body_definitions.make_body_definition("candidate", candidate_syntax);
    const cut_trace trace = reader.read_cut(cut{.body = syntax.get(), .root = sum, .frontier = {}});
    std::optional<cut_replacement> prepared = preparer.try_prepare(trace, candidate);
    ASSERT_TRUE(prepared.has_value());
    sut.replace_cut(std::move(prepared.value()));
    expect_trace_is_fresh();
}

TEST_F(CutReplacerIntegrationTest, APrimitiveCanBeTheCandidate) {
    // model(x) = (x + 1) + 1; cut the outer add down to both of its children: add itself stands in.
    const body_t syntax = make_body({int_type});
    const node_id inner = call(*syntax, add, {param(*syntax, 0), call(*syntax, one, {})});
    const node_id constant = call(*syntax, one, {});
    const node_id root = call(*syntax, add, {inner, constant});
    syntax->set_root(root);
    trace_model(syntax, 2);

    const cut_trace trace = reader.read_cut(cut{.body = syntax.get(), .root = root, .frontier = {inner, constant}});
    EXPECT_FALSE(trace.region.reads_arguments);
    std::optional<cut_replacement> prepared = preparer.try_prepare(trace, add);
    ASSERT_TRUE(prepared.has_value());
    const size_t slack_before = slack_sum();
    sut.replace_cut(std::move(prepared.value()));
    EXPECT_EQ(syntax->get_nodes().size(), 5u);
    EXPECT_EQ(slack_sum(), slack_before);
    expect_trace_is_fresh();
}

TEST_F(CutReplacerIntegrationTest, ACandidateOfTheWrongTypeIsRefused) {
    const body_t syntax = make_body({int_type});
    const node_id x = param(*syntax, 0);
    const node_id root = call(*syntax, add, {x, call(*syntax, one, {})});
    syntax->set_root(root);
    trace_model(syntax, 1);
    const cut_trace trace = reader.read_cut(cut{.body = syntax.get(), .root = root, .frontier = {x}});
    EXPECT_FALSE(preparer.try_prepare(trace, one).has_value());
    expect_trace_is_fresh();
}

TEST_F(CutReplacerIntegrationTest, ACandidateThatSpendsMoreThanTheSlackAndTheFreedStepsIsRefused) {
    // model(x) = x + 1 spends 3 steps of 60 with its own call. A candidate that counts up by ones spends too many.
    const body_t syntax = make_body({int_type});
    const node_id x = param(*syntax, 0);
    const node_id root = call(*syntax, add, {x, call(*syntax, one, {})});
    syntax->set_root(root);
    trace_model(syntax, 1);

    // slow(a, b) = a + 1 wrapped in 30 first(_, b + 1): 1 + 2 + 30 * 3 = 93 steps with its call, over the 59 it has.
    const body_t slow_syntax = make_body({int_type, int_type});
    node_id value = call(*slow_syntax, add, {param(*slow_syntax, 0), call(*slow_syntax, one, {})});
    for (size_t count = 0; count < 30; ++count)
        value = call(*slow_syntax, first, {value, call(*slow_syntax, add, {param(*slow_syntax, 1),
                                                                         call(*slow_syntax, one, {})})});
    slow_syntax->set_root(value);
    const definition_t slow = body_definitions.make_body_definition("slow", slow_syntax);

    const cut_trace trace = reader.read_cut(cut{.body = syntax.get(), .root = root, .frontier = {x}});
    EXPECT_FALSE(preparer.try_prepare(trace, slow).has_value());
    EXPECT_TRUE(registry.get_scratch_invocations(slow_syntax.get()).empty());
    expect_trace_is_fresh();
}

TEST_F(CutReplacerIntegrationTest, ACandidateMaySpendExactlyTheSlackAndTheFreedSteps) {
    // model(x) = x + 1 has 60 - 3 = 57 steps of slack and frees 2; the candidate below spends 59 with its call.
    const body_t syntax = make_body({int_type});
    const node_id x = param(*syntax, 0);
    const node_id root = call(*syntax, add, {x, call(*syntax, one, {})});
    syntax->set_root(root);
    trace_model(syntax, 1);

    // exact(a, b) = a + 1 wrapped in 18 first(_, b + 1) and one first(_, one): 1 + 2 + 18 * 3 + 2 = 59.
    const body_t exact_syntax = make_body({int_type, int_type});
    node_id value = call(*exact_syntax, add, {param(*exact_syntax, 0), call(*exact_syntax, one, {})});
    for (size_t count = 0; count < 18; ++count)
        value = call(*exact_syntax, first, {value, call(*exact_syntax, add, {param(*exact_syntax, 1),
                                                                           call(*exact_syntax, one, {})})});
    exact_syntax->set_root(call(*exact_syntax, first, {value, call(*exact_syntax, one, {})}));
    const definition_t exact = body_definitions.make_body_definition("exact", exact_syntax);

    const cut_trace trace = reader.read_cut(cut{.body = syntax.get(), .root = root, .frontier = {x}});
    std::optional<cut_replacement> prepared = preparer.try_prepare(trace, exact);
    ASSERT_TRUE(prepared.has_value());
    sut.replace_cut(std::move(prepared.value()));
    EXPECT_EQ(slack_sum(), 0u);
    expect_trace_is_fresh();

    // One more step anywhere is now refused: replace the candidate's call by itself wrapped in a first.
    const node_id planted = syntax->get_root();
    const body_t wrapper_syntax = make_body({int_type, int_type, int_type});
    wrapper_syntax->set_root(call(*wrapper_syntax, first,
                                  {call(*wrapper_syntax, exact, {param(*wrapper_syntax, 0),
                                                                 param(*wrapper_syntax, 1)}),
                                   param(*wrapper_syntax, 2)}));
    const definition_t wrapper = body_definitions.make_body_definition("wrapper", wrapper_syntax);
    const std::vector<node_id> children = std::get<node::call>(syntax->get_node(planted).content).children;
    const cut_trace again = reader.read_cut(cut{.body = syntax.get(), .root = planted, .frontier = children});
    EXPECT_FALSE(again.region.reads_arguments);
    EXPECT_FALSE(preparer.try_prepare(again, wrapper).has_value());
    expect_trace_is_fresh();
}

TEST_F(CutReplacerIntegrationTest, ACutWhoseOutputIsAFunctionIsNeverReplaced) {
    // model(x) = apply(increment, x); the reference is cut, and offered itself.
    const body_t increment_syntax = make_body({int_type});
    increment_syntax->set_root(call(*increment_syntax, add,
                                    {param(*increment_syntax, 0), call(*increment_syntax, one, {})}));
    const definition_t increment = body_definitions.make_body_definition("increment", increment_syntax);
    const body_t syntax = make_body({int_type});
    const node_id named = reference(*syntax, increment);
    syntax->set_root(call(*syntax, apply, {named, param(*syntax, 0)}));
    trace_model(syntax, 1);

    const body_t candidate_syntax = make_body({int_type});
    candidate_syntax->set_root(reference(*candidate_syntax, increment));
    const definition_t candidate = body_definitions.make_body_definition("candidate", candidate_syntax);
    const cut_trace trace = reader.read_cut(cut{.body = syntax.get(), .root = named, .frontier = {}});
    EXPECT_FALSE(preparer.try_prepare(trace, candidate).has_value());
    expect_trace_is_fresh();
}

TEST_F(CutReplacerIntegrationTest, ACandidateThatReachesTheCutsBodyIsRefused) {
    // model(x) = increment(x); a cut inside increment is offered a candidate that calls increment.
    const body_t increment_syntax = make_body({int_type});
    const node_id y = param(*increment_syntax, 0);
    const node_id sum = call(*increment_syntax, add, {y, call(*increment_syntax, one, {})});
    increment_syntax->set_root(sum);
    const definition_t increment = body_definitions.make_body_definition("increment", increment_syntax);
    const body_t syntax = make_body({int_type});
    syntax->set_root(call(*syntax, increment, {param(*syntax, 0)}));
    trace_model(syntax, 1);

    const body_t middle_syntax = make_body({int_type});
    middle_syntax->set_root(call(*middle_syntax, increment, {param(*middle_syntax, 0)}));
    const definition_t middle = body_definitions.make_body_definition("middle", middle_syntax);
    const body_t candidate_syntax = make_body({int_type, int_type});
    candidate_syntax->set_root(call(*candidate_syntax, middle, {param(*candidate_syntax, 0)}));
    const definition_t candidate = body_definitions.make_body_definition("candidate", candidate_syntax);

    const cut_trace trace = reader.read_cut(cut{.body = increment_syntax.get(), .root = sum, .frontier = {y}});
    EXPECT_FALSE(preparer.try_prepare(trace, candidate).has_value());
    EXPECT_TRUE(registry.get_scratch_invocations(increment_syntax.get()).empty());
    expect_trace_is_fresh();
}

TEST_F(CutReplacerIntegrationTest, ACutInAHelperIsReplacedInEveryInvocationOfTheHelper) {
    // model(x) = increment(increment(x)); increment(y) = y + 1 becomes first(y + 1, y) through a candidate.
    const body_t increment_syntax = make_body({int_type});
    const node_id y = param(*increment_syntax, 0);
    const node_id sum = call(*increment_syntax, add, {y, call(*increment_syntax, one, {})});
    increment_syntax->set_root(sum);
    const definition_t increment = body_definitions.make_body_definition("increment", increment_syntax);
    const body_t syntax = make_body({int_type});
    syntax->set_root(call(*syntax, increment, {call(*syntax, increment, {param(*syntax, 0)})}));
    trace_model(syntax, 2);

    const body_t candidate_syntax = make_body({int_type, int_type});
    candidate_syntax->set_root(call(*candidate_syntax, add,
                                    {param(*candidate_syntax, 1), call(*candidate_syntax, one, {})}));
    const definition_t candidate = body_definitions.make_body_definition("candidate", candidate_syntax);

    const cut_trace trace = reader.read_cut(cut{.body = increment_syntax.get(), .root = sum, .frontier = {y}});
    ASSERT_EQ(trace.rows.size(), 6u);
    std::optional<cut_replacement> prepared = preparer.try_prepare(trace, candidate);
    ASSERT_TRUE(prepared.has_value());
    const size_t slack_before = slack_sum();
    sut.replace_cut(std::move(prepared.value()));
    // Each of six rows frees two steps and spends three.
    EXPECT_EQ(slack_sum(), slack_before - 6);
    expect_trace_is_fresh();
}

TEST_F(CutReplacerIntegrationTest, ABodyThatRunsInsideItselfIsReplacedAtEveryDepth) {
    // twice(f, x) = apply(f, apply(f, x)); bump(y) = twice(increment, y); model(x) = twice(bump, x) = x + 4.
    // twice runs inside twice, through the function it is handed. Its whole body is cut and apply_twice stands in.
    const body_t increment_syntax = make_body({int_type});
    increment_syntax->set_root(call(*increment_syntax, add,
                                    {param(*increment_syntax, 0), call(*increment_syntax, one, {})}));
    const definition_t increment = body_definitions.make_body_definition("increment", increment_syntax);

    const body_t twice_syntax = make_body({unary_type, int_type});
    const node_id inner = call(*twice_syntax, apply, {param(*twice_syntax, 0), param(*twice_syntax, 1)});
    const node_id outer = call(*twice_syntax, apply, {param(*twice_syntax, 0), inner});
    twice_syntax->set_root(outer);
    const definition_t twice = body_definitions.make_body_definition("twice", twice_syntax);

    const body_t bump_syntax = make_body({int_type});
    bump_syntax->set_root(call(*bump_syntax, twice, {reference(*bump_syntax, increment), param(*bump_syntax, 0)}));
    const definition_t bump = body_definitions.make_body_definition("bump", bump_syntax);

    const body_t syntax = make_body({int_type});
    syntax->set_root(call(*syntax, twice, {reference(*syntax, bump), param(*syntax, 0)}));
    trace_model(syntax, 4);
    EXPECT_EQ(registry.get_accepted_invocations(twice_syntax.get()).size(), 9u);

    const cut_trace trace = reader.read_cut(cut{.body = twice_syntax.get(), .root = outer, .frontier = {}});
    // Only the outermost invocation of each data row survives the replacement.
    ASSERT_EQ(trace.rows.size(), 3u);
    std::optional<cut_replacement> prepared = preparer.try_prepare(trace, apply_twice);
    ASSERT_TRUE(prepared.has_value());
    // Each outer row, then the two invocations of twice its call made.
    EXPECT_EQ(prepared.value().rows.size(), 9u);
    sut.replace_cut(std::move(prepared.value()));

    EXPECT_EQ(registry.get_accepted_invocations(twice_syntax.get()).size(), 9u);
    EXPECT_TRUE(registry.get_scratch_invocations(twice_syntax.get()).empty());
    EXPECT_EQ(twice_syntax->get_nodes().size(), 3u);
    expect_trace_is_fresh();
}

TEST_F(CutReplacerIntegrationTest, ARefusedCandidateForABodyThatRunsInsideItselfLeavesNothing) {
    const body_t increment_syntax = make_body({int_type});
    increment_syntax->set_root(call(*increment_syntax, add,
                                    {param(*increment_syntax, 0), call(*increment_syntax, one, {})}));
    const definition_t increment = body_definitions.make_body_definition("increment", increment_syntax);
    const body_t twice_syntax = make_body({unary_type, int_type});
    const node_id inner = call(*twice_syntax, apply, {param(*twice_syntax, 0), param(*twice_syntax, 1)});
    const node_id outer = call(*twice_syntax, apply, {param(*twice_syntax, 0), inner});
    twice_syntax->set_root(outer);
    const definition_t twice = body_definitions.make_body_definition("twice", twice_syntax);
    const body_t bump_syntax = make_body({int_type});
    bump_syntax->set_root(call(*bump_syntax, twice, {reference(*bump_syntax, increment), param(*bump_syntax, 0)}));
    const definition_t bump = body_definitions.make_body_definition("bump", bump_syntax);
    const body_t syntax = make_body({int_type});
    syntax->set_root(call(*syntax, twice, {reference(*syntax, bump), param(*syntax, 0)}));
    trace_model(syntax, 4);

    // apply agrees with twice on no row, but only after it ran bump, which ran twice.
    const cut_trace trace = reader.read_cut(cut{.body = twice_syntax.get(), .root = outer, .frontier = {}});
    EXPECT_FALSE(preparer.try_prepare(trace, apply).has_value());
    EXPECT_TRUE(registry.get_scratch_invocations(twice_syntax.get()).empty());
    EXPECT_TRUE(registry.get_scratch_invocations(bump_syntax.get()).empty());
    EXPECT_EQ(registry.get_accepted_invocations(twice_syntax.get()).size(), 9u);
    expect_trace_is_fresh();
}

TEST_F(CutReplacerIntegrationTest, ReplacementsChain) {
    // model(x) = ((x + 1) + 1) + 1. First the inner two adds become a + 2, then the whole becomes a + 3.
    const definition_t three = primitives.make_primitive_definition(
        "three", constant_type, [](record&, size_t&, const std::any*) { return std::any(3); });
    const body_t syntax = make_body({int_type});
    const node_id x = param(*syntax, 0);
    const node_id middle = call(*syntax, add, {call(*syntax, add, {x, call(*syntax, one, {})}),
                                               call(*syntax, one, {})});
    syntax->set_root(call(*syntax, add, {middle, call(*syntax, one, {})}));
    trace_model(syntax, 3);

    const body_t plus_two_syntax = make_body({int_type, int_type});
    plus_two_syntax->set_root(call(*plus_two_syntax, add,
                                   {param(*plus_two_syntax, 0), call(*plus_two_syntax, two, {})}));
    const definition_t plus_two = body_definitions.make_body_definition("plus_two", plus_two_syntax);
    std::optional<cut_replacement> first_prepared = preparer.try_prepare(
        reader.read_cut(cut{.body = syntax.get(), .root = middle, .frontier = {x}}), plus_two);
    ASSERT_TRUE(first_prepared.has_value());
    sut.replace_cut(std::move(first_prepared.value()));
    expect_trace_is_fresh();

    const body_t plus_three_syntax = make_body({int_type, int_type});
    plus_three_syntax->set_root(call(*plus_three_syntax, add,
                                     {param(*plus_three_syntax, 0), call(*plus_three_syntax, three, {})}));
    const definition_t plus_three = body_definitions.make_body_definition("plus_three", plus_three_syntax);
    std::optional<cut_replacement> second_prepared = preparer.try_prepare(
        reader.read_cut(cut{.body = syntax.get(), .root = syntax->get_root(), .frontier = {x}}), plus_three);
    ASSERT_TRUE(second_prepared.has_value());
    sut.replace_cut(std::move(second_prepared.value()));
    expect_trace_is_fresh();

    // The first candidate is named by nothing now: its definition, body and invocations are gone.
    EXPECT_TRUE(registry.get_accepted_invocations(plus_two_syntax.get()).empty());
    EXPECT_EQ(syntax->get_nodes().size(), 3u);
}

TEST_F(CutReplacerIntegrationTest, RowsOfOneDataRowShareWhatTheCutFreesWhicheverIsWrittenFirst) {
    // relay(f, x) = apply(f, x); model(x) = first(relay(slow, x), relay(increment, x)) takes its whole budget of 21.
    // The apply is cut. It frees 13 steps in one row and 4 in the other; the candidate takes 5 in each, so one row
    // alone takes more than it frees and only the two together fit.
    step_budget = 21;
    const body_t increment_syntax = make_body({int_type});
    increment_syntax->set_root(call(*increment_syntax, add,
                                    {param(*increment_syntax, 0), call(*increment_syntax, one, {})}));
    const definition_t increment = body_definitions.make_body_definition("increment", increment_syntax);
    const body_t slow_syntax = make_body({int_type});
    node_id value = call(*slow_syntax, add, {param(*slow_syntax, 0), call(*slow_syntax, one, {})});
    for (size_t count = 0; count < 3; ++count)
        value = call(*slow_syntax, first, {value, call(*slow_syntax, add, {param(*slow_syntax, 0),
                                                                         call(*slow_syntax, one, {})})});
    slow_syntax->set_root(value);
    const definition_t slow = body_definitions.make_body_definition("slow", slow_syntax);
    const body_t relay_syntax = make_body({unary_type, int_type});
    const node_id relayed_function = param(*relay_syntax, 0);
    const node_id relayed_value = param(*relay_syntax, 1);
    const node_id applied = call(*relay_syntax, apply, {relayed_function, relayed_value});
    relay_syntax->set_root(applied);
    const definition_t relay = body_definitions.make_body_definition("relay", relay_syntax);
    const body_t syntax = make_body({int_type});
    syntax->set_root(call(*syntax, first, {call(*syntax, relay, {reference(*syntax, slow), param(*syntax, 0)}),
                                           call(*syntax, relay, {reference(*syntax, increment), param(*syntax, 0)})}));
    trace_model(syntax, 1);
    ASSERT_EQ(slack_sum(), 0u);

    // candidate(f, x) = first(x + 1, one): 5 steps with its call.
    const body_t candidate_syntax = make_body({unary_type, int_type});
    candidate_syntax->set_root(call(*candidate_syntax, first,
                                    {call(*candidate_syntax, add,
                                          {param(*candidate_syntax, 1), call(*candidate_syntax, one, {})}),
                                     call(*candidate_syntax, one, {})}));
    const definition_t candidate = body_definitions.make_body_definition("candidate", candidate_syntax);
    std::optional<cut_replacement> prepared = preparer.try_prepare(
        reader.read_cut(cut{.body = relay_syntax.get(), .root = applied,
                            .frontier = {relayed_function, relayed_value}}),
        candidate);
    ASSERT_TRUE(prepared.has_value());
    sut.replace_cut(std::move(prepared.value()));
    EXPECT_EQ(slack_sum(), 3 * 7u);
    expect_trace_is_fresh();
}

TEST_F(CutReplacerIntegrationTest, ACandidateOneStepOverWhatADataRowsRowsFreeTogetherIsRefused) {
    // The same model with a budget of 21; a candidate of 9 steps a row takes 18 where 17 are freed.
    step_budget = 21;
    const body_t increment_syntax = make_body({int_type});
    increment_syntax->set_root(call(*increment_syntax, add,
                                    {param(*increment_syntax, 0), call(*increment_syntax, one, {})}));
    const definition_t increment = body_definitions.make_body_definition("increment", increment_syntax);
    const body_t slow_syntax = make_body({int_type});
    node_id value = call(*slow_syntax, add, {param(*slow_syntax, 0), call(*slow_syntax, one, {})});
    for (size_t count = 0; count < 3; ++count)
        value = call(*slow_syntax, first, {value, call(*slow_syntax, add, {param(*slow_syntax, 0),
                                                                         call(*slow_syntax, one, {})})});
    slow_syntax->set_root(value);
    const definition_t slow = body_definitions.make_body_definition("slow", slow_syntax);
    const body_t relay_syntax = make_body({unary_type, int_type});
    const node_id relayed_function = param(*relay_syntax, 0);
    const node_id relayed_value = param(*relay_syntax, 1);
    const node_id applied = call(*relay_syntax, apply, {relayed_function, relayed_value});
    relay_syntax->set_root(applied);
    const definition_t relay = body_definitions.make_body_definition("relay", relay_syntax);
    const body_t syntax = make_body({int_type});
    syntax->set_root(call(*syntax, first, {call(*syntax, relay, {reference(*syntax, slow), param(*syntax, 0)}),
                                           call(*syntax, relay, {reference(*syntax, increment), param(*syntax, 0)})}));
    trace_model(syntax, 1);

    // candidate(f, x) = first(first(first(x + 1, one), one), one): 9 steps with its call.
    const body_t candidate_syntax = make_body({unary_type, int_type});
    node_id result = call(*candidate_syntax, add, {param(*candidate_syntax, 1), call(*candidate_syntax, one, {})});
    for (size_t count = 0; count < 3; ++count)
        result = call(*candidate_syntax, first, {result, call(*candidate_syntax, one, {})});
    candidate_syntax->set_root(result);
    const definition_t candidate = body_definitions.make_body_definition("candidate", candidate_syntax);
    EXPECT_FALSE(preparer.try_prepare(reader.read_cut(cut{.body = relay_syntax.get(), .root = applied,
                                                          .frontier = {relayed_function, relayed_value}}),
                                      candidate)
                     .has_value());
    EXPECT_TRUE(registry.get_scratch_invocations(candidate_syntax.get()).empty());
    expect_trace_is_fresh();
}
