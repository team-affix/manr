#include <cstddef>
#include <memory>
#include <optional>
#include <set>
#include <utility>
#include <variant>
#include <vector>
#include <gtest/gtest.h>
#include "infrastructure/bit_reader.hpp"
#include "infrastructure/call_inliner.hpp"
#include "infrastructure/candidate_fitter.hpp"
#include "infrastructure/column_fitter.hpp"
#include "infrastructure/cut_copier.hpp"
#include "infrastructure/cut_extractor.hpp"
#include "infrastructure/cut_reader.hpp"
#include "infrastructure/cut_replacer.hpp"
#include "infrastructure/cycle_detector.hpp"
#include "infrastructure/definition_maker.hpp"
#include "infrastructure/evaluation_finder.hpp"
#include "infrastructure/id_maker.hpp"
#include "infrastructure/id_store.hpp"
#include "infrastructure/model_indexer.hpp"
#include "infrastructure/model_tracer.hpp"
#include "infrastructure/neighbourhood_warmer.hpp"
#include "infrastructure/node_indexer.hpp"
#include "infrastructure/node_replacer.hpp"
#include "infrastructure/node_unindexer.hpp"
#include "infrastructure/primitive_maker.hpp"
#include "infrastructure/reach_store.hpp"
#include "infrastructure/record_extractor.hpp"
#include "infrastructure/record_inliner.hpp"
#include "infrastructure/record_replacer.hpp"
#include "infrastructure/region_finder.hpp"
#include "infrastructure/row_reader.hpp"
#include "infrastructure/sample_fitter.hpp"
#include "infrastructure/sample_transposer.hpp"
#include "infrastructure/signature_finder.hpp"
#include "infrastructure/slack_finder.hpp"
#include "infrastructure/step_counter.hpp"
#include "infrastructure/syntax_extractor.hpp"
#include "infrastructure/syntax_inliner.hpp"
#include "infrastructure/syntax_replacer.hpp"
#include "infrastructure/trace.hpp"
#include "infrastructure/tracing_evaluator.hpp"

namespace {

using id_maker_t = id_maker<id_store, id_store>;
using definition_t = std::shared_ptr<const function_definition>;
using expression_t = std::shared_ptr<expression>;
using bits_t = std::vector<bool>;
using definition_maker_t = definition_maker<tracing_evaluator>;
using model_tracer_t = model_tracer<sample_transposer, sample_fitter, trace, trace>;
using slack_finder_t = slack_finder<trace, trace, step_counter>;
using row_reader_t = row_reader<step_counter>;
using cut_reader_t = cut_reader<region_finder, signature_finder, trace, evaluation_finder, row_reader_t>;
using candidate_fitter_t =
    candidate_fitter<cycle_detector, slack_finder_t, column_fitter, evaluation_finder, row_reader_t>;
using node_replacer_t = node_replacer<reach_store, reach_store, reach_store>;
using node_indexer_t = node_indexer<reach_store, reach_store, reach_store, reach_store, reach_store>;
using node_unindexer_t = node_unindexer<reach_store, reach_store, reach_store, reach_store, reach_store>;
using model_indexer_t = model_indexer<reach_store, node_indexer_t>;
using neighbourhood_warmer_t = neighbourhood_warmer<reach_store, reach_store, reach_store>;
using syntax_replacer_t = syntax_replacer<id_maker_t, node_replacer_t, node_indexer_t, node_unindexer_t,
                                          neighbourhood_warmer_t>;
using cut_replacer_t = cut_replacer<syntax_replacer_t, record_replacer, step_counter, trace, trace>;
using cut_copier_t = cut_copier<id_maker_t, definition_maker_t>;
using syntax_extractor_t = syntax_extractor<cut_copier_t, syntax_replacer_t>;
using record_extractor_t = record_extractor<record_replacer>;
using cut_extractor_t = cut_extractor<region_finder, signature_finder, trace, evaluation_finder, row_reader_t,
                                      slack_finder_t, syntax_extractor_t, record_extractor_t, trace, trace>;
using syntax_inliner_t = syntax_inliner<id_maker_t, node_replacer_t, node_indexer_t, node_unindexer_t,
                                        neighbourhood_warmer_t>;
using call_inliner_t = call_inliner<syntax_inliner_t, trace, evaluation_finder, record_inliner, step_counter,
                                    trace, trace>;

// Extracting a cut with every real component, alone, undone by inlining, and feeding a replacement. Declared in
// dependency order.
struct CutExtractorIntegrationTest : public ::testing::Test {
    size_t step_budget = 60;

    id_store next_id;
    id_maker_t ids{next_id, next_id};
    reach_store reach;
    node_replacer_t nodes{reach, reach, reach};
    neighbourhood_warmer_t warming{reach, reach, reach};
    node_indexer_t node_indexing{reach, reach, reach, reach, reach};
    node_unindexer_t node_unindexing{reach, reach, reach, reach, reach};
    model_indexer_t model_indexing{reach, node_indexing};
    tracing_evaluator evaluator;
    definition_maker_t definitions{evaluator};
    primitive_maker primitives;
    bit_reader bit_reading;
    sample_transposer transposer;
    sample_fitter sample_fitting;
    column_fitter column_fitting;
    trace kept;
    model_tracer_t tracer{transposer, sample_fitting, kept, kept};
    step_counter steps;
    slack_finder_t slacks{kept, kept, steps};
    evaluation_finder evaluations;
    cycle_detector cycles;
    region_finder regions;
    signature_finder signatures;
    row_reader_t rows{steps};
    cut_reader_t reader{regions, signatures, kept, evaluations, rows};
    candidate_fitter_t candidate_fitting{cycles, slacks, column_fitting, evaluations, rows};
    syntax_replacer_t syntax_replacing{ids, nodes, node_indexing, node_unindexing, warming};
    record_replacer record_replacing;
    cut_replacer_t replacer{syntax_replacing, record_replacing, steps, kept, kept};
    syntax_inliner_t syntax_inlining{ids, nodes, node_indexing, node_unindexing, warming};
    record_inliner record_inlining;
    call_inliner_t inliner{syntax_inlining, kept, evaluations, record_inlining, steps, kept, kept};
    cut_copier_t cut_copying{ids, definitions};
    syntax_extractor_t syntax_extracting{cut_copying, syntax_replacing};
    record_extractor_t record_extracting{record_replacing};
    cut_extractor_t sut{regions, signatures, kept, evaluations, rows, slacks, syntax_extracting, record_extracting,
                        kept, kept};

    definition_t one = primitives.make_primitive(
        "one", 0, [](record&, size_t&, const columns& arguments) {
            return bit_column::fill(arguments.row_count, true);
        });
    definition_t zero = primitives.make_primitive(
        "zero", 0, [](record&, size_t&, const columns& arguments) {
            return bit_column::fill(arguments.row_count, false);
        });
    definition_t exclusive_or = primitives.make_primitive("xor", 2, [this](record&, size_t&, const columns& arguments) {
        bits_t outputs(arguments.row_count);
        for (size_t row = 0; row < arguments.row_count; ++row)
            outputs[row] = bit_reading.read_bit(arguments.bits[0], row) != bit_reading.read_bit(arguments.bits[1], row);
        return bit_column::pack(outputs);
    });
    definition_t first = primitives.make_primitive(
        "first", 2, [](record&, size_t&, const columns& arguments) { return arguments.bits[0]; });
    // No function is a value, so a function is chosen by a bit: apply(s, x) calls `on_true` on x on the rows where s
    // holds and `on_false` on the others, and apply_twice(s, x) does it twice. Each test sets the two.
    definition_t on_true;
    definition_t on_false;
    definition_t apply = primitives.make_primitive(
        "apply", 2, [this](record& owner, size_t& remaining_steps, const columns& arguments) {
            return apply_function(arguments.bits[0], owner, remaining_steps, arguments.bits[1]);
        });
    definition_t apply_twice = primitives.make_primitive(
        "apply_twice", 2, [this](record& owner, size_t& remaining_steps, const columns& arguments) {
            const bit_column once = apply_function(arguments.bits[0], owner, remaining_steps, arguments.bits[1]);
            return apply_function(arguments.bits[0], owner, remaining_steps, once);
        });

    definition_t model;
    std::vector<sample> samples{sample{.inputs = {true}, .outputs = {}},
                                sample{.inputs = {false}, .outputs = {}},
                                sample{.inputs = {true}, .outputs = {}}};

    // Splits the rows by their selector: `on_true` is called on the values of the rows where it holds, then
    // `on_false` on the others, each on its own rows alone and not at all if it has none (so its evaluation has fewer
    // rows than the caller's), and each row's bit goes back to its place. Both calls spend from the one counter.
    bit_column apply_function(const bit_column& selectors, record& owner, size_t& remaining_steps,
                              const bit_column& values) {
        bits_t outputs(values.row_count);
        for (const bool selected : {true, false}) {
            std::vector<size_t> places;
            bits_t chosen_values;
            for (size_t row = 0; row < values.row_count; ++row) {
                if (bit_reading.read_bit(selectors, row) != selected) continue;
                places.push_back(row);
                chosen_values.push_back(bit_reading.read_bit(values, row));
            }
            if (places.empty()) continue;
            const columns chosen{.row_count = places.size(), .bits = {bit_column::pack(chosen_values)}};
            const definition_t& applied = selected ? on_true : on_false;
            const bit_column applied_outputs = applied->callable(owner, remaining_steps, chosen);
            for (size_t index = 0; index < places.size(); ++index)
                outputs[places[index]] = bit_reading.read_bit(applied_outputs, index);
        }
        return bit_column::pack(outputs);
    }
    expression_t make_expression(size_t parameter_count) {
        return std::make_shared<expression>(
            expression{.parameter_count = parameter_count, .roots = {}, .nodes = {}});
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
    // Makes the model and traces it on the samples; its output at each root is x, flipped where `flips` says.
    void trace_model(const expression_t& e, std::vector<bool> flips) {
        model = definitions.make_definition("model", e);
        for (sample& seen : samples) {
            seen.outputs.clear();
            for (const bool flipped : flips)
                seen.outputs.push_back(seen.inputs[0] != flipped);
        }
        ASSERT_TRUE(tracer.trace_model(*model, samples, step_budget));
        if (reach.get_callers(e.get()) == 0) model_indexing.index_model(*e);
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
    // What the store lists must be what listing the model afresh gives: the same nodes, each with the same parent (none
    // for a root), and calls, each expression reached with as many callers, and the same helpers, in any order and
    // each once.
    void expect_reach_is_fresh() {
        reach_store fresh;
        node_indexer_t fresh_node_indexing{fresh, fresh, fresh, fresh, fresh};
        model_indexer_t fresh_model_indexing{fresh, fresh_node_indexing};
        fresh_model_indexing.index_model(*model->expression);
        std::set<std::pair<expression*, node_id>> kept_nodes;
        std::set<std::pair<expression*, node_id>> fresh_nodes;
        for (size_t index = 0; index < reach.get_node_count(); ++index)
            kept_nodes.insert(reach.get_node(index));
        for (size_t index = 0; index < fresh.get_node_count(); ++index)
            fresh_nodes.insert(fresh.get_node(index));
        EXPECT_EQ(kept_nodes.size(), reach.get_node_count());
        EXPECT_EQ(kept_nodes, fresh_nodes);
        for (const auto& [e, id] : kept_nodes)
            EXPECT_EQ(reach.get_parent(id), fresh.get_parent(id)) << "node " << id;
        // Heat is history, so it is not compared with a fresh listing; it only stays between the least and the most.
        for (const auto& [e, id] : kept_nodes) {
            EXPECT_GE(reach.get_heat(id), k_core_min_heat) << "node " << id;
            EXPECT_LE(reach.get_heat(id), k_core_max_heat) << "node " << id;
        }
        std::set<std::pair<expression*, node_id>> kept_calls;
        std::set<std::pair<expression*, node_id>> fresh_calls;
        for (size_t index = 0; index < reach.get_call_count(); ++index)
            kept_calls.insert(reach.get_call(index));
        for (size_t index = 0; index < fresh.get_call_count(); ++index)
            fresh_calls.insert(fresh.get_call(index));
        EXPECT_EQ(kept_calls.size(), reach.get_call_count());
        EXPECT_EQ(kept_calls, fresh_calls);
        std::set<const expression*> reached{model->expression.get()};
        for (const auto& [e, id] : kept_nodes)
            reached.insert(e);
        for (const auto& [e, id] : fresh_nodes)
            reached.insert(e);
        for (const std::shared_ptr<const function_definition>& helper : reach.get_helpers())
            reached.insert(helper->expression.get());
        for (const expression* const e : reached)
            EXPECT_EQ(reach.get_callers(e), fresh.get_callers(e));
        const std::set<std::shared_ptr<const function_definition>> kept_helpers(reach.get_helpers().begin(),
                                                                                reach.get_helpers().end());
        const std::set<std::shared_ptr<const function_definition>> fresh_helpers(fresh.get_helpers().begin(),
                                                                                 fresh.get_helpers().end());
        EXPECT_EQ(kept_helpers.size(), reach.get_helpers().size());
        EXPECT_EQ(kept_helpers, fresh_helpers);
    }
    // The kept trace must be what tracing the model afresh on the same samples gives: record for record, the same
    // output columns, steps, evaluations (expression, argument columns, owners) and node IDs, all the way down, every
    // record with a bit for each row of its evaluation; and each root's kept step total must be a fresh count of it.
    void expect_trace_is_fresh() {
        trace fresh;
        model_tracer_t fresh_tracer{transposer, sample_fitting, fresh, fresh};
        ASSERT_TRUE(fresh_tracer.trace_model(*model, samples, kept.get_budget()));
        ASSERT_EQ(kept.get_records().size(), fresh.get_records().size());
        for (size_t index = 0; index < fresh.get_records().size(); ++index) {
            const record& kept_root = kept.get_records()[index];
            EXPECT_EQ(kept_root.outputs.row_count, samples.size());
            EXPECT_EQ(kept.get_steps(kept_root), steps.count_steps(kept_root));
            EXPECT_EQ(kept.get_steps(kept_root), fresh.get_steps(fresh.get_records()[index]));
        }
        std::vector<std::pair<const record*, const record*>> pending;
        for (size_t index = 0; index < fresh.get_records().size(); ++index)
            pending.emplace_back(&kept.get_records()[index], &fresh.get_records()[index]);
        while (!pending.empty()) {
            const auto [kept_record, fresh_record] = pending.back();
            pending.pop_back();
            EXPECT_EQ(kept_record->outputs, fresh_record->outputs);
            EXPECT_EQ(kept_record->steps, fresh_record->steps);
            ASSERT_EQ(kept_record->evaluations.size(), fresh_record->evaluations.size());
            for (size_t index = 0; index < fresh_record->evaluations.size(); ++index) {
                const evaluation& kept_evaluation = *kept_record->evaluations[index];
                const evaluation& fresh_evaluation = *fresh_record->evaluations[index];
                ASSERT_EQ(kept_evaluation.expression, fresh_evaluation.expression);
                EXPECT_EQ(kept_evaluation.arguments, fresh_evaluation.arguments);
                EXPECT_EQ(kept_evaluation.owners, fresh_evaluation.owners);
                ASSERT_EQ(kept_evaluation.records.size(), fresh_evaluation.records.size());
                auto kept_node = kept_evaluation.records.begin();
                for (const auto& [id, fresh_node] : fresh_evaluation.records) {
                    ASSERT_EQ(kept_node->first, id);
                    EXPECT_EQ(kept_node->second.outputs.row_count, kept_evaluation.arguments.row_count);
                    pending.emplace_back(&kept_node->second, &fresh_node);
                    ++kept_node;
                }
            }
        }
    }
};

}

TEST_F(CutExtractorIntegrationTest, ACutBecomesAHelperAndACallToIt) {
    // model(x) = (x ^ 1) ^ 1; the inner xor is extracted down to x: helper(a, b) = a ^ 1.
    const expression_t e = make_expression(1);
    const node_id x = param(*e, 0);
    const node_id inner = call(*e, exclusive_or, {x, call(*e, one, {})});
    e->roots = {call(*e, exclusive_or, {inner, call(*e, one, {})})};
    trace_model(e, {false});
    const size_t slack_before = slack_sum();

    const definition_t helper =
        sut.try_extract_cut(cut{.expression = e.get(), .root = inner, .frontier = {x}}, "helper");
    ASSERT_NE(helper, nullptr);
    EXPECT_EQ(helper->name, "helper");
    EXPECT_EQ(helper->parameter_count, 2u);
    ASSERT_NE(helper->expression, nullptr);
    EXPECT_EQ(helper->expression->nodes.size(), 3u);
    EXPECT_EQ(helper->expression->roots.size(), 1u);
    // xor(helper(x, x'), one)
    EXPECT_EQ(e->nodes.size(), 5u);
    EXPECT_FALSE(e->nodes.contains(inner));
    const node::call& outer = std::get<node::call>(e->nodes.at(e->roots.front()).content);
    const node::call& placed = std::get<node::call>(e->nodes.at(outer.children.front()).content);
    EXPECT_EQ(placed.definition, helper);
    ASSERT_EQ(placed.children.size(), 2u);
    EXPECT_EQ(placed.children.front(), x);
    // One evaluation of the helper, on every row: its arguments are what the cut saw, the edge x then the argument x.
    const std::vector<evaluation*> made =
        evaluations.find_evaluations(kept.get_records().front(), helper->expression.get(), {});
    ASSERT_EQ(made.size(), 1u);
    EXPECT_EQ(made.front()->arguments, (columns{.row_count = 3, .bits = {bit_column::pack({true, false, true}),
                                                                         bit_column::pack({true, false, true})}}));
    EXPECT_EQ(made.front()->records.at(helper->expression->roots.front()).outputs,
              bit_column::pack({false, true, false}));
    // The new call's step, on every row of the one trace record.
    EXPECT_EQ(slack_sum(), slack_before - 1);
    expect_trace_is_fresh();
    expect_reach_is_fresh();
}

TEST_F(CutExtractorIntegrationTest, ExtractingThenInliningGivesBackTheSyntaxTheRecordsAndTheSlack) {
    const expression_t e = make_expression(1);
    const node_id x = param(*e, 0);
    const node_id inner = call(*e, exclusive_or, {x, call(*e, one, {})});
    e->roots = {call(*e, exclusive_or, {inner, call(*e, one, {})})};
    trace_model(e, {false});
    const size_t slack_before = slack_sum();

    definition_t helper = sut.try_extract_cut(cut{.expression = e.get(), .root = inner, .frontier = {x}}, "helper");
    ASSERT_NE(helper, nullptr);
    const std::weak_ptr<const function_definition> watched = helper;
    helper.reset();
    const node_id placed = std::get<node::call>(e->nodes.at(e->roots.front()).content).children.front();
    EXPECT_TRUE(inliner.try_inline_call(*e, placed));

    EXPECT_EQ(e->nodes.size(), 5u);
    const node::call& outer = std::get<node::call>(e->nodes.at(e->roots.front()).content);
    const node::call& restored = std::get<node::call>(e->nodes.at(outer.children.front()).content);
    EXPECT_EQ(restored.definition, exclusive_or);
    EXPECT_EQ(restored.children.front(), x);
    EXPECT_EQ(slack_sum(), slack_before);
    // Neither the syntax nor the trace keeps the helper.
    EXPECT_TRUE(watched.expired());
    expect_trace_is_fresh();
    expect_reach_is_fresh();
}

TEST_F(CutExtractorIntegrationTest, ACutWithNoLeafGivesAHelperOverItsEdgesAlone) {
    // The outer xor of (x ^ 1) ^ 1, down to both children: helper(a, b) = a ^ b.
    const expression_t e = make_expression(1);
    const node_id inner = call(*e, exclusive_or, {param(*e, 0), call(*e, one, {})});
    const node_id constant = call(*e, one, {});
    const node_id root = call(*e, exclusive_or, {inner, constant});
    e->roots = {root};
    trace_model(e, {false});

    const definition_t helper =
        sut.try_extract_cut(cut{.expression = e.get(), .root = root, .frontier = {inner, constant}}, "helper");
    ASSERT_NE(helper, nullptr);
    EXPECT_EQ(helper->parameter_count, 2u);
    EXPECT_EQ(helper->expression->nodes.size(), 3u);
    EXPECT_EQ(e->nodes.size(), 5u);
    EXPECT_EQ(std::get<node::call>(e->nodes.at(e->roots.front()).content).children,
              (std::vector<node_id>{inner, constant}));
    expect_trace_is_fresh();
    expect_reach_is_fresh();
}

TEST_F(CutExtractorIntegrationTest, ACutThatReadsAParamTwiceIsExtractedAndInlinedBack) {
    // model(x) = first(x, x ^ x); x ^ x is extracted with no frontier: helper(a) = a ^ a.
    const expression_t e = make_expression(1);
    const node_id doubled = call(*e, exclusive_or, {param(*e, 0), param(*e, 0)});
    e->roots = {call(*e, first, {param(*e, 0), doubled})};
    trace_model(e, {false});
    const size_t slack_before = slack_sum();

    const definition_t helper =
        sut.try_extract_cut(cut{.expression = e.get(), .root = doubled, .frontier = {}}, "helper");
    ASSERT_NE(helper, nullptr);
    EXPECT_EQ(helper->parameter_count, 1u);
    expect_trace_is_fresh();
    expect_reach_is_fresh();
    const node_id placed = std::get<node::call>(e->nodes.at(e->roots.front()).content).children.back();
    EXPECT_TRUE(inliner.try_inline_call(*e, placed));
    EXPECT_EQ(e->nodes.size(), 5u);
    EXPECT_EQ(slack_sum(), slack_before);
    expect_trace_is_fresh();
    expect_reach_is_fresh();
}

TEST_F(CutExtractorIntegrationTest, ATraceRecordWithNoStepLeftRefusesAndNothingChanges) {
    // model(x) = x ^ 1 wrapped in 19 first(_, x ^ 1): 1 + 2 + 19 * 3 = 60 steps, the whole budget.
    const expression_t e = make_expression(1);
    const node_id x = param(*e, 0);
    const node_id flipped = call(*e, exclusive_or, {x, call(*e, one, {})});
    node_id value = flipped;
    for (size_t count = 0; count < 19; ++count)
        value = call(*e, first, {value, call(*e, exclusive_or, {param(*e, 0), call(*e, one, {})})});
    e->roots = {value};
    trace_model(e, {true});
    ASSERT_EQ(slack_sum(), 0u);
    const expression before = *e;

    EXPECT_EQ(sut.try_extract_cut(cut{.expression = e.get(), .root = flipped, .frontier = {x}}, "helper"), nullptr);
    EXPECT_EQ(*e, before);
    expect_trace_is_fresh();
    expect_reach_is_fresh();
}

TEST_F(CutExtractorIntegrationTest, ATraceRecordNeedsAStepForEachOfItsRows) {
    // model(x) = increment(increment(x)) spends 7 steps a sample; the cut in increment has two rows under the trace
    // record, one for each evaluation of increment, each holding all three samples.
    const expression_t increment_expression = make_expression(1);
    const node_id y = param(*increment_expression, 0);
    const node_id flipped = call(*increment_expression, exclusive_or, {y, call(*increment_expression, one, {})});
    increment_expression->roots = {flipped};
    const definition_t increment = definitions.make_definition("increment", increment_expression);
    const expression_t e = make_expression(1);
    e->roots = {call(*e, increment, {call(*e, increment, {param(*e, 0)})})};
    const cut extracted{.expression = increment_expression.get(), .root = flipped, .frontier = {y}};

    step_budget = 8;
    trace_model(e, {false});
    const expression before = *increment_expression;
    EXPECT_EQ(sut.try_extract_cut(extracted, "helper"), nullptr);
    EXPECT_EQ(*increment_expression, before);
    expect_trace_is_fresh();
    expect_reach_is_fresh();

    step_budget = 9;
    trace_model(e, {false});
    const definition_t helper = sut.try_extract_cut(extracted, "helper");
    ASSERT_NE(helper, nullptr);
    EXPECT_EQ(count_evaluations(helper->expression), 2u);
    EXPECT_EQ(slack_sum(), 0u);
    expect_trace_is_fresh();
    expect_reach_is_fresh();
}

TEST_F(CutExtractorIntegrationTest, ACutInAnExpressionThatRunsInsideItselfIsExtractedInEveryEvaluation) {
    // twice(s, x) = apply(s, apply(s, x)); bump(y) = twice(zero, y); model(x) = twice(one, x), where apply runs bump
    // on true and increment on false. The outer apply of twice is extracted down to the inner one; the evaluations
    // it made move with its record.
    const expression_t increment_expression = make_expression(1);
    increment_expression->roots = {call(*increment_expression, exclusive_or,
                                        {param(*increment_expression, 0), call(*increment_expression, one, {})})};
    const definition_t increment = definitions.make_definition("increment", increment_expression);
    const expression_t twice_expression = make_expression(2);
    const node_id inner = call(*twice_expression, apply, {param(*twice_expression, 0), param(*twice_expression, 1)});
    const node_id outer = call(*twice_expression, apply, {param(*twice_expression, 0), inner});
    twice_expression->roots = {outer};
    const definition_t twice = definitions.make_definition("twice", twice_expression);
    const expression_t bump_expression = make_expression(1);
    bump_expression->roots = {
        call(*bump_expression, twice, {call(*bump_expression, zero, {}), param(*bump_expression, 0)})};
    const definition_t bump = definitions.make_definition("bump", bump_expression);
    on_true = bump;
    on_false = increment;
    const expression_t e = make_expression(1);
    e->roots = {call(*e, twice, {call(*e, one, {}), param(*e, 0)})};
    trace_model(e, {false});
    const size_t slack_before = slack_sum();

    const definition_t helper =
        sut.try_extract_cut(cut{.expression = twice_expression.get(), .root = outer, .frontier = {inner}}, "helper");
    ASSERT_NE(helper, nullptr);
    EXPECT_EQ(helper->parameter_count, 3u);
    EXPECT_EQ(count_evaluations(helper->expression), 3u);
    EXPECT_EQ(count_evaluations(twice_expression), 3u);
    EXPECT_EQ(slack_sum(), slack_before - 3);
    expect_trace_is_fresh();
    expect_reach_is_fresh();

    EXPECT_TRUE(inliner.try_inline_call(*twice_expression, twice_expression->roots.front()));
    EXPECT_EQ(twice_expression->nodes.size(), 5u);
    EXPECT_EQ(count_evaluations(helper->expression), 0u);
    EXPECT_EQ(slack_sum(), slack_before);
    expect_trace_is_fresh();
    expect_reach_is_fresh();
}

TEST_F(CutExtractorIntegrationTest, AnExtractedHelperCanStandInForAnotherCutThatAgreesWithIt) {
    // model(x) = (x ^ 1) ^ 1: the inner xor becomes helper(a, b) = a ^ 1, which then replaces the outer xor, cut
    // down to the call put in its place.
    const expression_t e = make_expression(1);
    const node_id x = param(*e, 0);
    const node_id inner = call(*e, exclusive_or, {x, call(*e, one, {})});
    const node_id root = call(*e, exclusive_or, {inner, call(*e, one, {})});
    e->roots = {root};
    trace_model(e, {false});

    const definition_t helper =
        sut.try_extract_cut(cut{.expression = e.get(), .root = inner, .frontier = {x}}, "helper");
    ASSERT_NE(helper, nullptr);
    const node_id placed = std::get<node::call>(e->nodes.at(root).content).children.front();
    std::optional<replacement> fitted = candidate_fitting.fit_candidate(
        reader.read_cut(cut{.expression = e.get(), .root = root, .frontier = {placed}}), helper);
    ASSERT_TRUE(fitted.has_value());
    replacer.replace_cut(std::move(fitted.value()));
    EXPECT_EQ(count_evaluations(helper->expression), 2u);
    expect_trace_is_fresh();
    expect_reach_is_fresh();
}

TEST_F(CutExtractorIntegrationTest, ACutInAnExpressionTheModelDoesNotRunIsExtractedWithNoRows) {
    const expression_t e = make_expression(1);
    e->roots = {call(*e, exclusive_or, {param(*e, 0), call(*e, one, {})})};
    trace_model(e, {true});
    const size_t slack_before = slack_sum();
    const expression_t spare = make_expression(1);
    const node_id flipped = call(*spare, exclusive_or, {param(*spare, 0), call(*spare, one, {})});
    spare->roots = {flipped};

    const definition_t helper =
        sut.try_extract_cut(cut{.expression = spare.get(), .root = flipped, .frontier = {}}, "helper");
    ASSERT_NE(helper, nullptr);
    EXPECT_EQ(spare->nodes.size(), 2u);
    EXPECT_EQ(count_evaluations(helper->expression), 0u);
    EXPECT_EQ(slack_sum(), slack_before);
    expect_trace_is_fresh();
    expect_reach_is_fresh();
}

TEST_F(CutExtractorIntegrationTest, ACutUnderTheSecondRootOfAModelIsExtractedAndInlinedBack) {
    // model(x) gives two bits: x ^ 1, and (x ^ 1) ^ 1. The whole second tree is extracted down to x: helper(a, b)
    // = (a ^ 1) ^ 1 takes the second root's place, and inlining it gives it back.
    const expression_t e = make_expression(1);
    const node_id first_root = call(*e, exclusive_or, {param(*e, 0), call(*e, one, {})});
    const node_id x = param(*e, 0);
    const node_id second_root =
        call(*e, exclusive_or, {call(*e, exclusive_or, {x, call(*e, one, {})}), call(*e, one, {})});
    e->roots = {first_root, second_root};
    trace_model(e, {true, false});
    // The model's call, then two steps for the first root and four for the second.
    EXPECT_EQ(slack_sum(), step_budget - 7);
    const size_t slack_before = slack_sum();
    const expression before = *e;

    definition_t helper =
        sut.try_extract_cut(cut{.expression = e.get(), .root = second_root, .frontier = {x}}, "helper");
    ASSERT_NE(helper, nullptr);
    EXPECT_EQ(helper->parameter_count, 2u);
    EXPECT_EQ(helper->expression->roots.size(), 1u);
    EXPECT_EQ(helper->expression->nodes.size(), 5u);
    ASSERT_EQ(e->roots.size(), 2u);
    EXPECT_EQ(e->roots.front(), first_root);
    const node_id placed = e->roots.back();
    EXPECT_NE(placed, second_root);
    EXPECT_FALSE(e->nodes.contains(second_root));
    EXPECT_EQ(std::get<node::call>(e->nodes.at(placed).content).definition, helper);
    EXPECT_EQ(std::get<node::call>(e->nodes.at(placed).content).children.front(), x);
    EXPECT_EQ(e->nodes.at(first_root), before.nodes.at(first_root));
    EXPECT_EQ(count_evaluations(helper->expression), 1u);
    EXPECT_EQ(slack_sum(), slack_before - 1);
    expect_trace_is_fresh();
    expect_reach_is_fresh();

    const std::weak_ptr<const function_definition> watched = helper;
    helper.reset();
    EXPECT_TRUE(inliner.try_inline_call(*e, placed));
    ASSERT_EQ(e->roots.size(), 2u);
    EXPECT_EQ(e->roots.front(), first_root);
    EXPECT_FALSE(e->nodes.contains(placed));
    const node::call& restored = std::get<node::call>(e->nodes.at(e->roots.back()).content);
    EXPECT_EQ(restored.definition, exclusive_or);
    EXPECT_EQ(std::get<node::call>(e->nodes.at(restored.children.front()).content).children.front(), x);
    EXPECT_EQ(e->nodes.size(), before.nodes.size());
    EXPECT_EQ(slack_sum(), slack_before);
    EXPECT_TRUE(watched.expired());
    expect_trace_is_fresh();
    expect_reach_is_fresh();
}

TEST_F(CutExtractorIntegrationTest, ACutInAHelperRunOnSomeRowsOfEachCallIsExtractedOnThoseRows) {
    // model(x) = apply(x, x), where apply runs increment(y) = y ^ 1 on either side: once on the rows where x holds,
    // once on the row where it does not. The xor in increment is extracted in both evaluations, each on its own rows.
    const expression_t increment_expression = make_expression(1);
    const node_id y = param(*increment_expression, 0);
    const node_id flipped = call(*increment_expression, exclusive_or, {y, call(*increment_expression, one, {})});
    increment_expression->roots = {flipped};
    const definition_t increment = definitions.make_definition("increment", increment_expression);
    on_true = increment;
    on_false = increment;
    const expression_t e = make_expression(1);
    e->roots = {call(*e, apply, {param(*e, 0), param(*e, 0)})};
    trace_model(e, {true});
    const size_t slack_before = slack_sum();

    const definition_t helper =
        sut.try_extract_cut(cut{.expression = increment_expression.get(), .root = flipped, .frontier = {y}}, "helper");
    ASSERT_NE(helper, nullptr);
    std::vector<columns> arguments;
    for (const evaluation* const found :
         evaluations.find_evaluations(kept.get_records().front(), helper->expression.get(), {}))
        arguments.push_back(found->arguments);
    EXPECT_EQ(arguments, (std::vector<columns>{columns{.row_count = 2, .bits = {bit_column::pack({true, true}),
                                                                                bit_column::pack({true, true})}},
                                               columns{.row_count = 1, .bits = {bit_column::pack({false}),
                                                                                bit_column::pack({false})}}}));
    // Each evaluation spends the new call's step; both count against every row of the one counter.
    EXPECT_EQ(slack_sum(), slack_before - 2);
    expect_trace_is_fresh();
    expect_reach_is_fresh();
}
