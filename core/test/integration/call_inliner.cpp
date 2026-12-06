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
#include "infrastructure/call_inliner.hpp"
#include "infrastructure/call_record_inliner.hpp"
#include "infrastructure/call_syntax_inliner.hpp"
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
using call_syntax_inliner_t = call_syntax_inliner<body_table, node_id_maker>;
using call_inliner_t =
    call_inliner<call_syntax_inliner_t, call_record_inliner, invocation_registry, survivor_finder,
                 step_propagator_t>;

// Inlining a call with every real component, alone and after a replacement. Declared in dependency order: what is
// destroyed last comes first.
struct CallInlinerIntegrationTest : public ::testing::Test {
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
    cut_replacer_t replacer{syntax_replacer, record_replacer, accepter, propagator};
    call_syntax_inliner_t syntax_inliner{bodies, ids};
    call_record_inliner record_inliner;
    call_inliner_t sut{syntax_inliner, record_inliner, registry, survivors, propagator};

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

TEST_F(CallInlinerIntegrationTest, ACallToABodyIsReplacedByTheBodysSyntaxAndRecords) {
    // model(x) = increment(x) + 1; increment(y) = y + 1.
    const body_t increment_syntax = make_body({int_type});
    increment_syntax->set_root(call(*increment_syntax, add,
                                    {param(*increment_syntax, 0), call(*increment_syntax, one, {})}));
    const definition_t increment = body_definitions.make_body_definition("increment", increment_syntax);
    const body_t syntax = make_body({int_type});
    const node_id x = param(*syntax, 0);
    const node_id called = call(*syntax, increment, {x});
    syntax->set_root(call(*syntax, add, {called, call(*syntax, one, {})}));
    trace_model(syntax, 2);
    const size_t slack_before = slack_sum();

    EXPECT_TRUE(sut.try_inline_call(*syntax, called));
    // add(add(x, one), one): the call is gone and x is the inner add's own child.
    EXPECT_EQ(syntax->get_nodes().size(), 5u);
    const node::call& outer = std::get<node::call>(syntax->get_node(syntax->get_root()).content);
    const node::call& inner = std::get<node::call>(syntax->get_node(outer.children.front()).content);
    EXPECT_EQ(inner.definition, add);
    EXPECT_EQ(inner.children.front(), x);
    EXPECT_EQ(slack_sum(), slack_before + 3);
    EXPECT_TRUE(registry.get_accepted_invocations(increment_syntax.get()).empty());
    expect_trace_is_fresh();
}

TEST_F(CallInlinerIntegrationTest, ACallToAPrimitiveIsNotInlined) {
    const body_t syntax = make_body({int_type});
    const node_id root = call(*syntax, add, {param(*syntax, 0), call(*syntax, one, {})});
    syntax->set_root(root);
    trace_model(syntax, 1);
    EXPECT_FALSE(sut.try_inline_call(*syntax, root));
    EXPECT_EQ(syntax->get_nodes().size(), 3u);
    expect_trace_is_fresh();
}

TEST_F(CallInlinerIntegrationTest, AnArgumentNoParamReadsIsErasedWithWhatItSpent) {
    // model(x) = ignore(increment(x), x); ignore(a, b) = b + 1 never reads a.
    const body_t increment_syntax = make_body({int_type});
    increment_syntax->set_root(call(*increment_syntax, add,
                                    {param(*increment_syntax, 0), call(*increment_syntax, one, {})}));
    const definition_t increment = body_definitions.make_body_definition("increment", increment_syntax);
    const body_t ignore_syntax = make_body({int_type, int_type});
    ignore_syntax->set_root(call(*ignore_syntax, add, {param(*ignore_syntax, 1), call(*ignore_syntax, one, {})}));
    const definition_t ignore = body_definitions.make_body_definition("ignore", ignore_syntax);
    const body_t syntax = make_body({int_type});
    const node_id called = call(*syntax, ignore, {call(*syntax, increment, {param(*syntax, 0)}), param(*syntax, 0)});
    syntax->set_root(called);
    trace_model(syntax, 1);
    const size_t slack_before = slack_sum();

    EXPECT_TRUE(sut.try_inline_call(*syntax, called));
    EXPECT_EQ(syntax->get_nodes().size(), 3u);
    // The call of ignore, and the unread argument: the call of increment and its two calls.
    EXPECT_EQ(slack_sum(), slack_before + 3 * 4);
    EXPECT_TRUE(registry.get_accepted_invocations(increment_syntax.get()).empty());
    expect_trace_is_fresh();
}

TEST_F(CallInlinerIntegrationTest, AParamReadTwiceIsInlinedWhenItsArgumentIsAParam) {
    // model(x) = double(x) + 1; double(a) = a + a.
    const body_t double_syntax = make_body({int_type});
    double_syntax->set_root(call(*double_syntax, add, {param(*double_syntax, 0), param(*double_syntax, 0)}));
    const definition_t doubled = body_definitions.make_body_definition("double", double_syntax);
    const body_t syntax = make_body({int_type});
    const node_id called = call(*syntax, doubled, {param(*syntax, 0)});
    syntax->set_root(call(*syntax, first, {param(*syntax, 0), called}));
    trace_model(syntax, 0);

    EXPECT_TRUE(sut.try_inline_call(*syntax, called));
    EXPECT_EQ(syntax->get_nodes().size(), 5u);
    expect_trace_is_fresh();
}

TEST_F(CallInlinerIntegrationTest, AParamReadTwiceIsNotInlinedWhenItsArgumentIsAComputation) {
    // model(x) = double(x + 1) would compute x + 1 twice.
    const body_t double_syntax = make_body({int_type});
    double_syntax->set_root(call(*double_syntax, add, {param(*double_syntax, 0), param(*double_syntax, 0)}));
    const definition_t doubled = body_definitions.make_body_definition("double", double_syntax);
    const body_t syntax = make_body({int_type});
    const node_id called = call(*syntax, doubled, {call(*syntax, add, {param(*syntax, 0), call(*syntax, one, {})})});
    syntax->set_root(call(*syntax, first, {param(*syntax, 0), called}));
    trace_model(syntax, 0);

    EXPECT_FALSE(sut.try_inline_call(*syntax, called));
    EXPECT_EQ(syntax->get_nodes().size(), 6u);
    expect_trace_is_fresh();
}

TEST_F(CallInlinerIntegrationTest, ABodyThatIsOnlyAParamInlinesToItsArgument) {
    // model(x) = identity(x + 1).
    const body_t identity_syntax = make_body({int_type});
    identity_syntax->set_root(param(*identity_syntax, 0));
    const definition_t identity = body_definitions.make_body_definition("identity", identity_syntax);
    const body_t syntax = make_body({int_type});
    const node_id sum = call(*syntax, add, {param(*syntax, 0), call(*syntax, one, {})});
    const node_id called = call(*syntax, identity, {sum});
    syntax->set_root(called);
    trace_model(syntax, 1);

    EXPECT_TRUE(sut.try_inline_call(*syntax, called));
    EXPECT_EQ(syntax->get_root(), sum);
    EXPECT_EQ(syntax->get_nodes().size(), 3u);
    expect_trace_is_fresh();
}

TEST_F(CallInlinerIntegrationTest, ACalleeCalledElsewhereStaysAndKeepsItsOtherInvocations) {
    // model(x) = increment(increment(x)); only the outer call is inlined.
    const body_t increment_syntax = make_body({int_type});
    increment_syntax->set_root(call(*increment_syntax, add,
                                    {param(*increment_syntax, 0), call(*increment_syntax, one, {})}));
    const definition_t increment = body_definitions.make_body_definition("increment", increment_syntax);
    const body_t syntax = make_body({int_type});
    const node_id outer = call(*syntax, increment, {call(*syntax, increment, {param(*syntax, 0)})});
    syntax->set_root(outer);
    trace_model(syntax, 2);

    EXPECT_TRUE(sut.try_inline_call(*syntax, outer));
    EXPECT_EQ(registry.get_accepted_invocations(increment_syntax.get()).size(), 3u);
    EXPECT_EQ(increment_syntax->get_nodes().size(), 3u);
    expect_trace_is_fresh();
    EXPECT_TRUE(sut.try_inline_call(*syntax, std::get<node::call>(
        syntax->get_node(syntax->get_root()).content).children.front()));
    EXPECT_TRUE(registry.get_accepted_invocations(increment_syntax.get()).empty());
    expect_trace_is_fresh();
}

TEST_F(CallInlinerIntegrationTest, ACallInsideAHelperIsInlinedInEveryInvocationOfTheHelper) {
    // model(x) = bump(bump(x)); bump(y) = increment(y); the call in bump is inlined.
    const body_t increment_syntax = make_body({int_type});
    increment_syntax->set_root(call(*increment_syntax, add,
                                    {param(*increment_syntax, 0), call(*increment_syntax, one, {})}));
    const definition_t increment = body_definitions.make_body_definition("increment", increment_syntax);
    const body_t bump_syntax = make_body({int_type});
    const node_id called = call(*bump_syntax, increment, {param(*bump_syntax, 0)});
    bump_syntax->set_root(called);
    const definition_t bump = body_definitions.make_body_definition("bump", bump_syntax);
    const body_t syntax = make_body({int_type});
    syntax->set_root(call(*syntax, bump, {call(*syntax, bump, {param(*syntax, 0)})}));
    trace_model(syntax, 2);
    const size_t slack_before = slack_sum();

    EXPECT_TRUE(sut.try_inline_call(*bump_syntax, called));
    EXPECT_EQ(slack_sum(), slack_before + 6);
    expect_trace_is_fresh();
}

TEST_F(CallInlinerIntegrationTest, ACallThatAppliesAFunctionKeepsTheInvocationsItMadeWhenInlined) {
    // model(x) = wrap(x); wrap(y) = apply_twice(increment, y): the invocations of increment move up with their
    // record.
    const body_t increment_syntax = make_body({int_type});
    increment_syntax->set_root(call(*increment_syntax, add,
                                    {param(*increment_syntax, 0), call(*increment_syntax, one, {})}));
    const definition_t increment = body_definitions.make_body_definition("increment", increment_syntax);
    const body_t wrap_syntax = make_body({int_type});
    wrap_syntax->set_root(call(*wrap_syntax, apply_twice,
                               {reference(*wrap_syntax, increment), param(*wrap_syntax, 0)}));
    const definition_t wrap = body_definitions.make_body_definition("wrap", wrap_syntax);
    const body_t syntax = make_body({int_type});
    const node_id called = call(*syntax, wrap, {param(*syntax, 0)});
    syntax->set_root(called);
    trace_model(syntax, 2);

    EXPECT_TRUE(sut.try_inline_call(*syntax, called));
    EXPECT_EQ(registry.get_accepted_invocations(increment_syntax.get()).size(), 6u);
    expect_trace_is_fresh();
}

TEST_F(CallInlinerIntegrationTest, AReplacementThenAnInlineLeavesTheCandidatesSyntaxInPlaceOfTheCut) {
    // model(x) = (x + 1) + 1; the whole body becomes candidate(x, x) with candidate(a, b) = a + 2, then a + 2 itself.
    const body_t syntax = make_body({int_type});
    const node_id x = param(*syntax, 0);
    const node_id root = call(*syntax, add, {call(*syntax, add, {x, call(*syntax, one, {})}), call(*syntax, one, {})});
    syntax->set_root(root);
    trace_model(syntax, 2);

    const body_t candidate_syntax = make_body({int_type, int_type});
    candidate_syntax->set_root(call(*candidate_syntax, add,
                                    {param(*candidate_syntax, 0), call(*candidate_syntax, two, {})}));
    definition_t candidate = body_definitions.make_body_definition("candidate", candidate_syntax);
    std::optional<cut_replacement> prepared = preparer.try_prepare(
        reader.read_cut(cut{.body = syntax.get(), .root = root, .frontier = {x}}), candidate);
    ASSERT_TRUE(prepared.has_value());
    replacer.replace_cut(std::move(prepared.value()));
    const function_definition* const watched = candidate.get();
    candidate.reset();

    EXPECT_TRUE(sut.try_inline_call(*syntax, syntax->get_root()));
    // add(x, two): the unread param the replacement planted is gone, and so is the candidate.
    EXPECT_EQ(syntax->get_nodes().size(), 3u);
    const node::call& sum = std::get<node::call>(syntax->get_node(syntax->get_root()).content);
    EXPECT_EQ(sum.definition, add);
    EXPECT_EQ(sum.children.front(), x);
    EXPECT_EQ(bodies.get(watched), nullptr);
    EXPECT_EQ(slack_sum(), 3 * (step_budget - 3));
    expect_trace_is_fresh();
}

TEST_F(CallInlinerIntegrationTest, ACandidateThatReadsAnArgumentTwiceIsInlinedAfterItsReplacement) {
    // model(x) = (x + x) + 1 on a leaf cut: x + x with no frontier becomes candidate(x) = x + x, then is inlined.
    const body_t syntax = make_body({int_type});
    const node_id doubled = call(*syntax, add, {param(*syntax, 0), param(*syntax, 0)});
    syntax->set_root(call(*syntax, first, {param(*syntax, 0), doubled}));
    trace_model(syntax, 0);

    const body_t candidate_syntax = make_body({int_type});
    candidate_syntax->set_root(call(*candidate_syntax, add,
                                    {param(*candidate_syntax, 0), param(*candidate_syntax, 0)}));
    const definition_t candidate = body_definitions.make_body_definition("candidate", candidate_syntax);
    std::optional<cut_replacement> prepared = preparer.try_prepare(
        reader.read_cut(cut{.body = syntax.get(), .root = doubled, .frontier = {}}), candidate);
    ASSERT_TRUE(prepared.has_value());
    replacer.replace_cut(std::move(prepared.value()));
    expect_trace_is_fresh();
    const node_id planted = std::get<node::call>(syntax->get_node(syntax->get_root()).content).children.back();
    EXPECT_TRUE(sut.try_inline_call(*syntax, planted));
    EXPECT_EQ(syntax->get_nodes().size(), 5u);
    expect_trace_is_fresh();
}

TEST_F(CallInlinerIntegrationTest, ABodyThatRunsInsideItselfIsInlinedAtEveryDepth) {
    // twice(f, x) = step(f, step(f, x)); step(g, y) = apply(g, y); bump(y) = twice(increment, y);
    // model(x) = twice(bump, x). The outer call of step in twice is inlined; twice runs inside twice.
    const body_t increment_syntax = make_body({int_type});
    increment_syntax->set_root(call(*increment_syntax, add,
                                    {param(*increment_syntax, 0), call(*increment_syntax, one, {})}));
    const definition_t increment = body_definitions.make_body_definition("increment", increment_syntax);
    const body_t step_syntax = make_body({unary_type, int_type});
    step_syntax->set_root(call(*step_syntax, apply, {param(*step_syntax, 0), param(*step_syntax, 1)}));
    const definition_t step = body_definitions.make_body_definition("step", step_syntax);
    const body_t twice_syntax = make_body({unary_type, int_type});
    const node_id inner = call(*twice_syntax, step, {param(*twice_syntax, 0), param(*twice_syntax, 1)});
    const node_id outer = call(*twice_syntax, step, {param(*twice_syntax, 0), inner});
    twice_syntax->set_root(outer);
    const definition_t twice = body_definitions.make_body_definition("twice", twice_syntax);
    const body_t bump_syntax = make_body({int_type});
    bump_syntax->set_root(call(*bump_syntax, twice, {reference(*bump_syntax, increment), param(*bump_syntax, 0)}));
    const definition_t bump = body_definitions.make_body_definition("bump", bump_syntax);
    const body_t syntax = make_body({int_type});
    syntax->set_root(call(*syntax, twice, {reference(*syntax, bump), param(*syntax, 0)}));
    trace_model(syntax, 4);

    EXPECT_TRUE(sut.try_inline_call(*twice_syntax, outer));
    expect_trace_is_fresh();
    EXPECT_TRUE(sut.try_inline_call(*twice_syntax, inner));
    expect_trace_is_fresh();
    EXPECT_TRUE(registry.get_accepted_invocations(step_syntax.get()).empty());
}

TEST_F(CallInlinerIntegrationTest, AnInvocationOfTheCallerMadeUnderAnUnreadArgumentGoesWithTheArgument) {
    // keep(a, b) = a + 1 never reads b. chain(f, x) = keep(x, apply(f, x)); wrap(y) = chain(increment, y);
    // model(x) = chain(wrap, x). Inlining keep in chain erases the apply, under which chain ran again.
    const body_t increment_syntax = make_body({int_type});
    increment_syntax->set_root(call(*increment_syntax, add,
                                    {param(*increment_syntax, 0), call(*increment_syntax, one, {})}));
    const definition_t increment = body_definitions.make_body_definition("increment", increment_syntax);
    const body_t keep_syntax = make_body({int_type, int_type});
    keep_syntax->set_root(call(*keep_syntax, add, {param(*keep_syntax, 0), call(*keep_syntax, one, {})}));
    const definition_t keep = body_definitions.make_body_definition("keep", keep_syntax);
    const body_t chain_syntax = make_body({unary_type, int_type});
    const node_id applied = call(*chain_syntax, apply, {param(*chain_syntax, 0), param(*chain_syntax, 1)});
    const node_id called = call(*chain_syntax, keep, {param(*chain_syntax, 1), applied});
    chain_syntax->set_root(called);
    const definition_t chain = body_definitions.make_body_definition("chain", chain_syntax);
    const body_t wrap_syntax = make_body({int_type});
    wrap_syntax->set_root(call(*wrap_syntax, chain, {reference(*wrap_syntax, increment), param(*wrap_syntax, 0)}));
    const definition_t wrap = body_definitions.make_body_definition("wrap", wrap_syntax);
    const body_t syntax = make_body({int_type});
    syntax->set_root(call(*syntax, chain, {reference(*syntax, wrap), param(*syntax, 0)}));
    trace_model(syntax, 1);
    ASSERT_EQ(registry.get_accepted_invocations(chain_syntax.get()).size(), 6u);

    EXPECT_TRUE(sut.try_inline_call(*chain_syntax, called));
    EXPECT_EQ(registry.get_accepted_invocations(chain_syntax.get()).size(), 3u);
    EXPECT_TRUE(registry.get_accepted_invocations(wrap_syntax.get()).empty());
    expect_trace_is_fresh();
}
