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
#include "infrastructure/cut_extractor.hpp"
#include "infrastructure/cut_reader.hpp"
#include "infrastructure/cut_record_extractor.hpp"
#include "infrastructure/cut_record_replacer.hpp"
#include "infrastructure/cut_region_finder.hpp"
#include "infrastructure/cut_replacer.hpp"
#include "infrastructure/cut_row_reader.hpp"
#include "infrastructure/cut_signature_finder.hpp"
#include "infrastructure/cut_syntax_extractor.hpp"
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
using cut_syntax_extractor_t = cut_syntax_extractor<node_id_maker, body_definition_maker_t, cut_syntax_replacer_t>;
using cut_record_extractor_t = cut_record_extractor<cut_record_replacer, invocation_registry, invocation_registry>;
using cut_extractor_t =
    cut_extractor<cut_region_finder, cut_signature_finder_t, invocation_registry, cut_row_reader, root_finder,
                  slack_finder_t, cut_syntax_extractor_t, cut_record_extractor_t, step_propagator_t>;

// Extracting a cut with every real component, alone and undone by inlining. Declared in dependency order: what is
// destroyed last comes first.
struct CutExtractorIntegrationTest : public ::testing::Test {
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
    call_inliner_t inliner{syntax_inliner, record_inliner, registry, survivors, propagator};
    cut_syntax_extractor_t syntax_extractor{ids, body_definitions, syntax_replacer};
    cut_record_extractor_t record_extractor{record_replacer, registry, registry};
    cut_extractor_t sut{region_finder, signature_finder, registry, row_reader, roots, slacks, syntax_extractor,
                        record_extractor, propagator};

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

TEST_F(CutExtractorIntegrationTest, ACutBecomesAHelperAndACallToIt) {
    // model(x) = (x + 1) + 1; the inner add is extracted down to x: helper(a, b) = a + 1.
    const body_t syntax = make_body({int_type});
    const node_id x = param(*syntax, 0);
    const node_id inner = call(*syntax, add, {x, call(*syntax, one, {})});
    syntax->set_root(call(*syntax, add, {inner, call(*syntax, one, {})}));
    trace_model(syntax, 2);
    const size_t slack_before = slack_sum();

    const definition_t helper =
        sut.try_extract_cut(cut{.body = syntax.get(), .root = inner, .frontier = {x}}, "helper");
    ASSERT_NE(helper, nullptr);
    EXPECT_EQ(helper->name, "helper");
    EXPECT_EQ(helper->function_type, binary_type);
    const body* const helper_body = bodies.get(helper.get());
    ASSERT_NE(helper_body, nullptr);
    EXPECT_EQ(helper_body->get_nodes().size(), 3u);
    // add(helper(x, x'), one)
    EXPECT_EQ(syntax->get_nodes().size(), 5u);
    const node::call& outer = std::get<node::call>(syntax->get_node(syntax->get_root()).content);
    const node::call& planted = std::get<node::call>(syntax->get_node(outer.children.front()).content);
    EXPECT_EQ(planted.definition, helper);
    EXPECT_EQ(planted.children.front(), x);
    EXPECT_EQ(registry.get_accepted_invocations(helper_body).size(), 3u);
    EXPECT_EQ(slack_sum(), slack_before - 3);
    expect_trace_is_fresh();
}

TEST_F(CutExtractorIntegrationTest, ExtractingThenInliningGivesBackTheSyntaxTheRecordsAndTheSlack) {
    const body_t syntax = make_body({int_type});
    const node_id x = param(*syntax, 0);
    const node_id inner = call(*syntax, add, {x, call(*syntax, one, {})});
    syntax->set_root(call(*syntax, add, {inner, call(*syntax, one, {})}));
    trace_model(syntax, 2);
    const size_t slack_before = slack_sum();

    definition_t helper = sut.try_extract_cut(cut{.body = syntax.get(), .root = inner, .frontier = {x}}, "helper");
    ASSERT_NE(helper, nullptr);
    const function_definition* const watched = helper.get();
    helper.reset();
    const node_id planted = std::get<node::call>(syntax->get_node(syntax->get_root()).content).children.front();
    EXPECT_TRUE(inliner.try_inline_call(*syntax, planted));

    EXPECT_EQ(syntax->get_nodes().size(), 5u);
    const node::call& outer = std::get<node::call>(syntax->get_node(syntax->get_root()).content);
    const node::call& restored = std::get<node::call>(syntax->get_node(outer.children.front()).content);
    EXPECT_EQ(restored.definition, add);
    EXPECT_EQ(restored.children.front(), x);
    EXPECT_EQ(slack_sum(), slack_before);
    EXPECT_EQ(bodies.get(watched), nullptr);
    expect_trace_is_fresh();
}

TEST_F(CutExtractorIntegrationTest, ACutWithNoLeafGivesAHelperOverItsEdgesAlone) {
    // The outer add of (x + 1) + 1, down to both children: helper(a, b) = a + b.
    const body_t syntax = make_body({int_type});
    const node_id inner = call(*syntax, add, {param(*syntax, 0), call(*syntax, one, {})});
    const node_id constant = call(*syntax, one, {});
    const node_id root = call(*syntax, add, {inner, constant});
    syntax->set_root(root);
    trace_model(syntax, 2);

    const definition_t helper =
        sut.try_extract_cut(cut{.body = syntax.get(), .root = root, .frontier = {inner, constant}}, "helper");
    ASSERT_NE(helper, nullptr);
    EXPECT_EQ(helper->function_type, binary_type);
    EXPECT_EQ(syntax->get_nodes().size(), 5u);
    expect_trace_is_fresh();
}

TEST_F(CutExtractorIntegrationTest, ACutThatReadsAParamTwiceIsExtractedAndInlinedBack) {
    // model(x) = first(x, x + x); x + x is extracted with no frontier: helper(a) = a + a.
    const body_t syntax = make_body({int_type});
    const node_id doubled = call(*syntax, add, {param(*syntax, 0), param(*syntax, 0)});
    syntax->set_root(call(*syntax, first, {param(*syntax, 0), doubled}));
    trace_model(syntax, 0);
    const size_t slack_before = slack_sum();

    const definition_t helper =
        sut.try_extract_cut(cut{.body = syntax.get(), .root = doubled, .frontier = {}}, "helper");
    ASSERT_NE(helper, nullptr);
    EXPECT_EQ(helper->function_type, unary_type);
    expect_trace_is_fresh();
    const node_id planted = std::get<node::call>(syntax->get_node(syntax->get_root()).content).children.back();
    EXPECT_TRUE(inliner.try_inline_call(*syntax, planted));
    EXPECT_EQ(syntax->get_nodes().size(), 5u);
    EXPECT_EQ(slack_sum(), slack_before);
    expect_trace_is_fresh();
}

TEST_F(CutExtractorIntegrationTest, ADataRowWithNoStepLeftRefusesAndNothingChanges) {
    // model(x) = x + 1 wrapped in 19 first(_, x + 1): 1 + 2 + 19 * 3 = 60 steps, the whole budget.
    const body_t syntax = make_body({int_type});
    const node_id x = param(*syntax, 0);
    const node_id sum = call(*syntax, add, {x, call(*syntax, one, {})});
    node_id value = sum;
    for (size_t count = 0; count < 19; ++count)
        value = call(*syntax, first, {value, call(*syntax, add, {param(*syntax, 0), call(*syntax, one, {})})});
    syntax->set_root(value);
    trace_model(syntax, 1);
    ASSERT_EQ(slack_sum(), 0u);
    const size_t node_count = syntax->get_nodes().size();

    EXPECT_EQ(sut.try_extract_cut(cut{.body = syntax.get(), .root = sum, .frontier = {x}}, "helper"), nullptr);
    EXPECT_EQ(syntax->get_nodes().size(), node_count);
    expect_trace_is_fresh();
}

TEST_F(CutExtractorIntegrationTest, ACutInABodyThatRunsInsideItselfIsExtractedInEveryInvocation) {
    // twice(f, x) = apply(f, apply(f, x)); bump(y) = twice(increment, y); model(x) = twice(bump, x).
    // The outer apply of twice is extracted down to the inner one; the invocations it made move with its record.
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
    const size_t slack_before = slack_sum();

    const definition_t helper =
        sut.try_extract_cut(cut{.body = twice_syntax.get(), .root = outer, .frontier = {inner}}, "helper");
    ASSERT_NE(helper, nullptr);
    EXPECT_EQ(registry.get_accepted_invocations(bodies.get(helper.get())).size(), 9u);
    EXPECT_EQ(slack_sum(), slack_before - 9);
    expect_trace_is_fresh();

    EXPECT_TRUE(inliner.try_inline_call(*twice_syntax, twice_syntax->get_root()));
    EXPECT_EQ(slack_sum(), slack_before);
    expect_trace_is_fresh();
}

TEST_F(CutExtractorIntegrationTest, AnExtractedHelperCanStandInForAnotherCutThatAgreesWithIt) {
    // model(x) = (x + 1) + 1: the inner add becomes helper(a, b) = a + 1, which then replaces the outer add, cut
    // down to the planted call.
    const body_t syntax = make_body({int_type});
    const node_id x = param(*syntax, 0);
    const node_id inner = call(*syntax, add, {x, call(*syntax, one, {})});
    const node_id root = call(*syntax, add, {inner, call(*syntax, one, {})});
    syntax->set_root(root);
    trace_model(syntax, 2);

    const definition_t helper =
        sut.try_extract_cut(cut{.body = syntax.get(), .root = inner, .frontier = {x}}, "helper");
    ASSERT_NE(helper, nullptr);
    const node_id planted = std::get<node::call>(syntax->get_node(root).content).children.front();
    std::optional<cut_replacement> prepared = preparer.try_prepare(
        reader.read_cut(cut{.body = syntax.get(), .root = root, .frontier = {planted}}), helper);
    ASSERT_TRUE(prepared.has_value());
    replacer.replace_cut(std::move(prepared.value()));
    EXPECT_EQ(registry.get_accepted_invocations(bodies.get(helper.get())).size(), 6u);
    expect_trace_is_fresh();
}
