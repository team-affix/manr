#include <cstddef>
#include <memory>
#include <optional>
#include <set>
#include <utility>
#include <variant>
#include <vector>
#include <gtest/gtest.h>
#include "infrastructure/bit_reader.hpp"
#include "infrastructure/candidate_fitter.hpp"
#include "infrastructure/column_fitter.hpp"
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
#include "infrastructure/record_replacer.hpp"
#include "infrastructure/region_finder.hpp"
#include "infrastructure/row_reader.hpp"
#include "infrastructure/sample_fitter.hpp"
#include "infrastructure/sample_transposer.hpp"
#include "infrastructure/signature_finder.hpp"
#include "infrastructure/slack_finder.hpp"
#include "infrastructure/step_counter.hpp"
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

// Reading a cut, fitting a candidate and writing the replacement, with every real component. Declared in dependency
// order.
struct CutReplacerIntegrationTest : public ::testing::Test {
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
    cut_replacer_t sut{syntax_replacing, record_replacing, steps, kept, kept};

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

TEST_F(CutReplacerIntegrationTest, TheTracedModelIsFresh) {
    const expression_t e = make_expression(1);
    e->roots = {call(*e, exclusive_or, {call(*e, exclusive_or, {param(*e, 0), call(*e, one, {})}), call(*e, one, {})})};
    trace_model(e, {false});
    // One trace record for all three samples, with the slack each row has.
    ASSERT_EQ(kept.get_records().size(), 1u);
    EXPECT_EQ(slack_sum(), step_budget - 5);
    expect_trace_is_fresh();
    expect_reach_is_fresh();
}

TEST_F(CutReplacerIntegrationTest, ACutIsReplacedByACallToACandidateThatAgrees) {
    // model(x) = (x ^ 1) ^ 1; the whole expression is cut, keeping x as an edge; candidate(a, b) = a ^ 0.
    const expression_t e = make_expression(1);
    const node_id x = param(*e, 0);
    const node_id root = call(*e, exclusive_or, {call(*e, exclusive_or, {x, call(*e, one, {})}), call(*e, one, {})});
    e->roots = {root};
    trace_model(e, {false});

    const expression_t candidate_expression = make_expression(2);
    candidate_expression->roots = {call(*candidate_expression, exclusive_or,
                                        {param(*candidate_expression, 0), call(*candidate_expression, zero, {})})};
    const definition_t candidate = definitions.make_definition("candidate", candidate_expression);

    const traced_cut traced = reader.read_cut(cut{.expression = e.get(), .root = root, .frontier = {x}});
    EXPECT_EQ(traced.signature, function_signature{.parameter_count = 2});
    // One cut row for the model's one evaluation, holding all three samples by column: the edge x, then the
    // argument x, and the bit the cut gave on each.
    ASSERT_EQ(traced.rows.size(), 1u);
    EXPECT_EQ(traced.rows[0].interior_steps, 4u);
    EXPECT_EQ(traced.rows[0].seen.inputs,
              (columns{.row_count = 3, .bits = {bit_column::pack({true, false, true}),
                                                bit_column::pack({true, false, true})}}));
    EXPECT_EQ(traced.rows[0].seen.output, bit_column::pack({true, false, true}));
    std::optional<replacement> fitted = candidate_fitting.fit_candidate(traced, candidate);
    ASSERT_TRUE(fitted.has_value());
    ASSERT_EQ(fitted.value().rows.size(), 1u);
    EXPECT_EQ(fitted.value().rows[0].call.outputs, bit_column::pack({true, false, true}));
    const size_t slack_before = slack_sum();
    sut.replace_cut(std::move(fitted.value()));

    // model(x) = candidate(x, x): the call, the edge and the new param.
    EXPECT_EQ(e->nodes.size(), 3u);
    ASSERT_EQ(e->roots.size(), 1u);
    const node::call& placed = std::get<node::call>(e->nodes.at(e->roots.front()).content);
    EXPECT_EQ(placed.definition, candidate);
    ASSERT_EQ(placed.children.size(), 2u);
    EXPECT_EQ(placed.children.front(), x);
    EXPECT_EQ(std::get<node::param>(e->nodes.at(placed.children.back()).content).index, 0u);
    // Four steps freed and three spent (the call, xor, zero) on every row of the one trace record.
    EXPECT_EQ(slack_sum(), slack_before + 1);
    EXPECT_EQ(count_evaluations(candidate_expression), 1u);
    expect_trace_is_fresh();
    expect_reach_is_fresh();
}

TEST_F(CutReplacerIntegrationTest, ACandidateThatDisagreesOnOneRowIsRefusedAndNothingChanges) {
    const expression_t e = make_expression(1);
    const node_id x = param(*e, 0);
    const node_id root = call(*e, exclusive_or, {call(*e, exclusive_or, {x, call(*e, one, {})}), call(*e, one, {})});
    e->roots = {root};
    trace_model(e, {false});

    // Always true: agrees on the two rows where x holds, not on the row where it does not.
    const definition_t candidate = primitives.make_primitive(
        "candidate", 2, [](record&, size_t&, const columns& arguments) {
            return bit_column::fill(arguments.row_count, true);
        });
    const traced_cut traced = reader.read_cut(cut{.expression = e.get(), .root = root, .frontier = {x}});
    EXPECT_FALSE(candidate_fitting.fit_candidate(traced, candidate).has_value());
    EXPECT_EQ(e->nodes.size(), 5u);
    EXPECT_EQ(e->roots, (std::vector<node_id>{root}));
    expect_trace_is_fresh();
    expect_reach_is_fresh();
}

TEST_F(CutReplacerIntegrationTest, ACandidateThatAgreesOnlyOnTheSeenInputsIsAccepted) {
    // model(x) = x ^ 1 on one sample.
    samples.resize(1);
    const expression_t e = make_expression(1);
    const node_id flipped = call(*e, exclusive_or, {param(*e, 0), call(*e, one, {})});
    e->roots = {flipped};
    trace_model(e, {true});

    // The one row has x = true and gives false: candidate(a) = zero() agrees there and nowhere else.
    const expression_t candidate_expression = make_expression(1);
    candidate_expression->roots = {call(*candidate_expression, zero, {})};
    const definition_t candidate = definitions.make_definition("candidate", candidate_expression);
    const traced_cut traced = reader.read_cut(cut{.expression = e.get(), .root = flipped, .frontier = {}});
    EXPECT_TRUE(traced.region.reads_arguments);
    std::optional<replacement> fitted = candidate_fitting.fit_candidate(traced, candidate);
    ASSERT_TRUE(fitted.has_value());
    sut.replace_cut(std::move(fitted.value()));
    EXPECT_EQ(e->nodes.size(), 2u);
    expect_trace_is_fresh();
    expect_reach_is_fresh();
}

TEST_F(CutReplacerIntegrationTest, ACandidateThatAgreesOnOneSeenRowButNotTheOtherIsRefused) {
    // model(x) = x ^ 1 on two samples whose x differ.
    samples = {sample{.inputs = {true}, .outputs = {}}, sample{.inputs = {false}, .outputs = {}}};
    const expression_t e = make_expression(1);
    const node_id flipped = call(*e, exclusive_or, {param(*e, 0), call(*e, one, {})});
    e->roots = {flipped};
    trace_model(e, {true});

    // candidate(a) = zero() agrees on the row x = true, not on the row x = false.
    const expression_t candidate_expression = make_expression(1);
    candidate_expression->roots = {call(*candidate_expression, zero, {})};
    const definition_t candidate = definitions.make_definition("candidate", candidate_expression);
    const traced_cut traced = reader.read_cut(cut{.expression = e.get(), .root = flipped, .frontier = {}});
    ASSERT_EQ(traced.rows.size(), 1u);
    EXPECT_EQ(traced.rows[0].seen.inputs, (columns{.row_count = 2, .bits = {bit_column::pack({true, false})}}));
    EXPECT_EQ(traced.rows[0].seen.output, bit_column::pack({false, true}));
    EXPECT_FALSE(candidate_fitting.fit_candidate(traced, candidate).has_value());
    EXPECT_EQ(e->nodes.size(), 3u);
    expect_trace_is_fresh();
    expect_reach_is_fresh();
}

TEST_F(CutReplacerIntegrationTest, APrimitiveCanBeTheCandidate) {
    // model(x) = (x ^ 1) ^ 1; cut the outer xor down to both of its children: xor itself stands in.
    const expression_t e = make_expression(1);
    const node_id inner = call(*e, exclusive_or, {param(*e, 0), call(*e, one, {})});
    const node_id constant = call(*e, one, {});
    const node_id root = call(*e, exclusive_or, {inner, constant});
    e->roots = {root};
    trace_model(e, {false});

    const traced_cut traced =
        reader.read_cut(cut{.expression = e.get(), .root = root, .frontier = {inner, constant}});
    EXPECT_FALSE(traced.region.reads_arguments);
    std::optional<replacement> fitted = candidate_fitting.fit_candidate(traced, exclusive_or);
    ASSERT_TRUE(fitted.has_value());
    const size_t slack_before = slack_sum();
    sut.replace_cut(std::move(fitted.value()));
    EXPECT_EQ(e->nodes.size(), 5u);
    EXPECT_FALSE(e->nodes.contains(root));
    EXPECT_EQ(std::get<node::call>(e->nodes.at(e->roots.front()).content).children,
              (std::vector<node_id>{inner, constant}));
    EXPECT_EQ(slack_sum(), slack_before);
    expect_trace_is_fresh();
    expect_reach_is_fresh();
}

TEST_F(CutReplacerIntegrationTest, ACandidateTakingTheWrongNumberOfInputsIsRefused) {
    const expression_t e = make_expression(1);
    const node_id x = param(*e, 0);
    const node_id root = call(*e, exclusive_or, {x, call(*e, one, {})});
    e->roots = {root};
    trace_model(e, {true});
    const traced_cut traced = reader.read_cut(cut{.expression = e.get(), .root = root, .frontier = {x}});
    EXPECT_FALSE(candidate_fitting.fit_candidate(traced, one).has_value());
    EXPECT_EQ(e->nodes.size(), 3u);
    expect_trace_is_fresh();
    expect_reach_is_fresh();
}

TEST_F(CutReplacerIntegrationTest, ACandidateThatSpendsMoreThanTheSlackAndTheFreedStepsIsRefused) {
    // model(x) = x ^ 1 spends 3 steps of 60 with its own call.
    const expression_t e = make_expression(1);
    const node_id x = param(*e, 0);
    const node_id root = call(*e, exclusive_or, {x, call(*e, one, {})});
    e->roots = {root};
    trace_model(e, {true});

    // slow(a, b) = a ^ 1 wrapped in 30 first(_, b ^ 1): 1 + 2 + 30 * 3 = 93 steps with its call, over the 59 it has.
    const expression_t slow_expression = make_expression(2);
    node_id value =
        call(*slow_expression, exclusive_or, {param(*slow_expression, 0), call(*slow_expression, one, {})});
    for (size_t count = 0; count < 30; ++count)
        value = call(*slow_expression, first,
                     {value, call(*slow_expression, exclusive_or,
                                  {param(*slow_expression, 1), call(*slow_expression, one, {})})});
    slow_expression->roots = {value};
    const definition_t slow = definitions.make_definition("slow", slow_expression);

    const traced_cut traced = reader.read_cut(cut{.expression = e.get(), .root = root, .frontier = {x}});
    EXPECT_FALSE(candidate_fitting.fit_candidate(traced, slow).has_value());
    EXPECT_EQ(e->nodes.size(), 3u);
    expect_trace_is_fresh();
    expect_reach_is_fresh();
}

TEST_F(CutReplacerIntegrationTest, ACandidateMaySpendExactlyTheSlackAndTheFreedSteps) {
    // model(x) = x ^ 1 has 60 - 3 = 57 steps of slack and frees 2; the candidate below spends 59 with its call.
    const expression_t e = make_expression(1);
    const node_id x = param(*e, 0);
    const node_id root = call(*e, exclusive_or, {x, call(*e, one, {})});
    e->roots = {root};
    trace_model(e, {true});

    // exact(a, b) = a ^ 1 wrapped in 18 first(_, b ^ 1) and one first(_, one): 1 + 2 + 18 * 3 + 2 = 59.
    const expression_t exact_expression = make_expression(2);
    node_id value =
        call(*exact_expression, exclusive_or, {param(*exact_expression, 0), call(*exact_expression, one, {})});
    for (size_t count = 0; count < 18; ++count)
        value = call(*exact_expression, first,
                     {value, call(*exact_expression, exclusive_or,
                                  {param(*exact_expression, 1), call(*exact_expression, one, {})})});
    exact_expression->roots = {call(*exact_expression, first, {value, call(*exact_expression, one, {})})};
    const definition_t exact = definitions.make_definition("exact", exact_expression);

    const traced_cut traced = reader.read_cut(cut{.expression = e.get(), .root = root, .frontier = {x}});
    std::optional<replacement> fitted = candidate_fitting.fit_candidate(traced, exact);
    ASSERT_TRUE(fitted.has_value());
    sut.replace_cut(std::move(fitted.value()));
    EXPECT_EQ(slack_sum(), 0u);
    expect_trace_is_fresh();
    expect_reach_is_fresh();

    // One step more is now refused: the call of exact, cut down to its children, offered first(exact(a, b), b).
    const node_id placed = e->roots.front();
    const expression_t wrapper_expression = make_expression(2);
    wrapper_expression->roots = {call(
        *wrapper_expression, first,
        {call(*wrapper_expression, exact, {param(*wrapper_expression, 0), param(*wrapper_expression, 1)}),
         param(*wrapper_expression, 1)})};
    const definition_t wrapper = definitions.make_definition("wrapper", wrapper_expression);
    const std::vector<node_id> children = std::get<node::call>(e->nodes.at(placed).content).children;
    const traced_cut again = reader.read_cut(cut{.expression = e.get(), .root = placed, .frontier = children});
    EXPECT_FALSE(again.region.reads_arguments);
    EXPECT_FALSE(candidate_fitting.fit_candidate(again, wrapper).has_value());
    expect_trace_is_fresh();
    expect_reach_is_fresh();
}

TEST_F(CutReplacerIntegrationTest, ACandidateThatReachesTheCutsExpressionIsRefused) {
    // model(x) = increment(x); a cut inside increment is offered a candidate that calls something that calls
    // increment.
    const expression_t increment_expression = make_expression(1);
    const node_id y = param(*increment_expression, 0);
    const node_id flipped = call(*increment_expression, exclusive_or, {y, call(*increment_expression, one, {})});
    increment_expression->roots = {flipped};
    const definition_t increment = definitions.make_definition("increment", increment_expression);
    const expression_t e = make_expression(1);
    e->roots = {call(*e, increment, {param(*e, 0)})};
    trace_model(e, {true});

    const expression_t middle_expression = make_expression(1);
    middle_expression->roots = {call(*middle_expression, increment, {param(*middle_expression, 0)})};
    const definition_t middle = definitions.make_definition("middle", middle_expression);
    const expression_t candidate_expression = make_expression(2);
    candidate_expression->roots = {call(*candidate_expression, middle, {param(*candidate_expression, 0)})};
    const definition_t candidate = definitions.make_definition("candidate", candidate_expression);

    const traced_cut traced =
        reader.read_cut(cut{.expression = increment_expression.get(), .root = flipped, .frontier = {y}});
    EXPECT_FALSE(candidate_fitting.fit_candidate(traced, candidate).has_value());
    EXPECT_EQ(increment_expression->nodes.size(), 3u);
    expect_trace_is_fresh();
    expect_reach_is_fresh();
}

TEST_F(CutReplacerIntegrationTest, ACutInAHelperIsReplacedInEveryEvaluationOfTheHelper) {
    // model(x) = increment(increment(x)); increment(y) = y ^ 1 becomes candidate(y, y) = y ^ 1.
    const expression_t increment_expression = make_expression(1);
    const node_id y = param(*increment_expression, 0);
    const node_id flipped = call(*increment_expression, exclusive_or, {y, call(*increment_expression, one, {})});
    increment_expression->roots = {flipped};
    const definition_t increment = definitions.make_definition("increment", increment_expression);
    const expression_t e = make_expression(1);
    e->roots = {call(*e, increment, {call(*e, increment, {param(*e, 0)})})};
    trace_model(e, {false});

    const expression_t candidate_expression = make_expression(2);
    candidate_expression->roots = {call(*candidate_expression, exclusive_or,
                                        {param(*candidate_expression, 1), call(*candidate_expression, one, {})})};
    const definition_t candidate = definitions.make_definition("candidate", candidate_expression);

    const traced_cut traced =
        reader.read_cut(cut{.expression = increment_expression.get(), .root = flipped, .frontier = {y}});
    // A cut row for each of the two evaluations of increment, each on all three samples.
    ASSERT_EQ(traced.rows.size(), 2u);
    EXPECT_EQ(traced.rows[0].seen.inputs.row_count, 3u);
    EXPECT_EQ(traced.rows[1].seen.inputs.row_count, 3u);
    std::optional<replacement> fitted = candidate_fitting.fit_candidate(traced, candidate);
    ASSERT_TRUE(fitted.has_value());
    const size_t slack_before = slack_sum();
    sut.replace_cut(std::move(fitted.value()));
    // Each of the two evaluations frees two steps and spends three on every row.
    EXPECT_EQ(slack_sum(), slack_before - 2);
    EXPECT_EQ(count_evaluations(increment_expression), 2u);
    EXPECT_EQ(count_evaluations(candidate_expression), 2u);
    expect_trace_is_fresh();
    expect_reach_is_fresh();
}

TEST_F(CutReplacerIntegrationTest, AnExpressionThatRunsInsideItselfIsReplacedAtEveryDepth) {
    // twice(s, x) = apply(s, apply(s, x)); bump(y) = twice(zero, y); model(x) = twice(one, x), where apply runs bump
    // on true and increment on false. twice runs inside twice, through bump. Its whole expression is cut and
    // apply_twice stands in, which runs twice again through bump.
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
    EXPECT_EQ(count_evaluations(twice_expression), 3u);

    const traced_cut traced = reader.read_cut(cut{.expression = twice_expression.get(), .root = outer, .frontier = {}});
    // Only the outermost evaluation under the trace record is kept by the replacement.
    ASSERT_EQ(traced.rows.size(), 1u);
    std::optional<replacement> fitted = candidate_fitting.fit_candidate(traced, apply_twice);
    ASSERT_TRUE(fitted.has_value());
    // The outer row, then the two evaluations of twice its call made.
    EXPECT_EQ(fitted.value().rows.size(), 3u);
    sut.replace_cut(std::move(fitted.value()));

    EXPECT_EQ(count_evaluations(twice_expression), 3u);
    EXPECT_EQ(twice_expression->nodes.size(), 3u);
    expect_trace_is_fresh();
    expect_reach_is_fresh();
}

TEST_F(CutReplacerIntegrationTest, ARefusedCandidateForAnExpressionThatRunsInsideItselfChangesNothing) {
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

    // apply agrees with twice on every outer row, but not on the evaluations of twice that its call of bump ran:
    // there it flips x once where twice flips it twice.
    const traced_cut traced = reader.read_cut(cut{.expression = twice_expression.get(), .root = outer, .frontier = {}});
    EXPECT_FALSE(candidate_fitting.fit_candidate(traced, apply).has_value());
    EXPECT_EQ(count_evaluations(twice_expression), 3u);
    EXPECT_EQ(twice_expression->nodes.size(), 5u);
    expect_trace_is_fresh();
    expect_reach_is_fresh();
}

TEST_F(CutReplacerIntegrationTest, ACandidateThatFitsOnlyOnceTheEvaluationsItRanAreRefundedIsRefused) {
    // The model above spends 27 steps. padded(s, x) is apply_twice that also calls one three times when it applies
    // bump: on the outer row it spends 23 + 3 of the 24 freed, and the 8 freed by each evaluation of twice it ran
    // come back only after; each of those rows then spends 7.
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
    // The padding is paid once for all the rows, if any of them applies bump.
    const definition_t padded = primitives.make_primitive(
        "padded", 2, [this](record& owner, size_t& remaining_steps, const columns& arguments) {
            const bit_column once = apply_function(arguments.bits[0], owner, remaining_steps, arguments.bits[1]);
            const bit_column output = apply_function(arguments.bits[0], owner, remaining_steps, once);
            bool applies_bump = false;
            for (size_t row = 0; row < arguments.row_count; ++row)
                applies_bump = applies_bump || bit_reading.read_bit(arguments.bits[0], row);
            const size_t padding = applies_bump ? 3 : 0;
            for (size_t count = 0; count < padding; ++count)
                one->callable(owner, remaining_steps, columns{.row_count = arguments.row_count, .bits = {}});
            return output;
        });

    // With one step of slack, the whole replacement would fit (27 - 24 + 26 - 2 * 8 + 2 * 7 = 27), the outer row
    // alone would not.
    step_budget = 28;
    trace_model(e, {false});
    ASSERT_EQ(slack_sum(), 1u);
    const traced_cut traced = reader.read_cut(cut{.expression = twice_expression.get(), .root = outer, .frontier = {}});
    EXPECT_FALSE(candidate_fitting.fit_candidate(traced, padded).has_value());
    expect_trace_is_fresh();
    expect_reach_is_fresh();

    // With two, it fits, and the replacement spends what it freed.
    step_budget = 29;
    trace_model(e, {false});
    std::optional<replacement> fitted = candidate_fitting.fit_candidate(
        reader.read_cut(cut{.expression = twice_expression.get(), .root = outer, .frontier = {}}), padded);
    ASSERT_TRUE(fitted.has_value());
    sut.replace_cut(std::move(fitted.value()));
    EXPECT_EQ(slack_sum(), 2u);
    expect_trace_is_fresh();
    expect_reach_is_fresh();
}

TEST_F(CutReplacerIntegrationTest, ReplacementsChain) {
    // model(x) = ((x ^ 1) ^ 1) ^ 1. First the inner two xors become a ^ 0, then the whole becomes a ^ 1.
    const expression_t e = make_expression(1);
    const node_id x = param(*e, 0);
    const node_id middle =
        call(*e, exclusive_or, {call(*e, exclusive_or, {x, call(*e, one, {})}), call(*e, one, {})});
    e->roots = {call(*e, exclusive_or, {middle, call(*e, one, {})})};
    trace_model(e, {true});

    const expression_t keep_expression = make_expression(2);
    keep_expression->roots = {
        call(*keep_expression, exclusive_or, {param(*keep_expression, 0), call(*keep_expression, zero, {})})};
    definition_t keep = definitions.make_definition("keep", keep_expression);
    std::optional<replacement> first_fitted = candidate_fitting.fit_candidate(
        reader.read_cut(cut{.expression = e.get(), .root = middle, .frontier = {x}}), keep);
    ASSERT_TRUE(first_fitted.has_value());
    sut.replace_cut(std::move(first_fitted.value()));
    expect_trace_is_fresh();
    expect_reach_is_fresh();

    const expression_t flip_expression = make_expression(2);
    flip_expression->roots = {
        call(*flip_expression, exclusive_or, {param(*flip_expression, 0), call(*flip_expression, one, {})})};
    const definition_t flip = definitions.make_definition("flip", flip_expression);
    std::optional<replacement> second_fitted = candidate_fitting.fit_candidate(
        reader.read_cut(cut{.expression = e.get(), .root = e->roots.front(), .frontier = {x}}), flip);
    ASSERT_TRUE(second_fitted.has_value());
    sut.replace_cut(std::move(second_fitted.value()));
    expect_trace_is_fresh();
    expect_reach_is_fresh();

    // The first candidate is named by nothing now: neither the syntax nor the trace keeps it.
    EXPECT_EQ(count_evaluations(keep_expression), 0u);
    EXPECT_EQ(e->nodes.size(), 3u);
    const std::weak_ptr<const function_definition> watched = keep;
    keep.reset();
    EXPECT_TRUE(watched.expired());
}

TEST_F(CutReplacerIntegrationTest, RowsOfOneTraceRecordShareWhatTheCutFreesWhicheverIsFittedFirst) {
    // relay(s, x) = apply(s, x), where apply runs slow on true and increment on false; model(x) =
    // first(relay(one, x), relay(zero, x)) takes its whole budget of 23. The apply is cut. It frees 13 steps in one
    // row and 4 in the other; the candidate takes 5 in each, so one row alone takes more than it frees and only the
    // two together fit.
    step_budget = 23;
    const expression_t increment_expression = make_expression(1);
    increment_expression->roots = {call(*increment_expression, exclusive_or,
                                        {param(*increment_expression, 0), call(*increment_expression, one, {})})};
    const definition_t increment = definitions.make_definition("increment", increment_expression);
    const expression_t slow_expression = make_expression(1);
    node_id value =
        call(*slow_expression, exclusive_or, {param(*slow_expression, 0), call(*slow_expression, one, {})});
    for (size_t count = 0; count < 3; ++count)
        value = call(*slow_expression, first,
                     {value, call(*slow_expression, exclusive_or,
                                  {param(*slow_expression, 0), call(*slow_expression, one, {})})});
    slow_expression->roots = {value};
    const definition_t slow = definitions.make_definition("slow", slow_expression);
    on_true = slow;
    on_false = increment;
    const expression_t relay_expression = make_expression(2);
    const node_id relayed_selector = param(*relay_expression, 0);
    const node_id relayed_value = param(*relay_expression, 1);
    const node_id applied = call(*relay_expression, apply, {relayed_selector, relayed_value});
    relay_expression->roots = {applied};
    const definition_t relay = definitions.make_definition("relay", relay_expression);
    const expression_t e = make_expression(1);
    e->roots = {call(*e, first, {call(*e, relay, {call(*e, one, {}), param(*e, 0)}),
                                 call(*e, relay, {call(*e, zero, {}), param(*e, 0)})})};
    trace_model(e, {true});
    ASSERT_EQ(slack_sum(), 0u);

    // candidate(s, x) = first(x ^ 1, one): 5 steps with its call.
    const expression_t candidate_expression = make_expression(2);
    candidate_expression->roots = {call(
        *candidate_expression, first,
        {call(*candidate_expression, exclusive_or,
              {param(*candidate_expression, 1), call(*candidate_expression, one, {})}),
         call(*candidate_expression, one, {})})};
    const definition_t candidate = definitions.make_definition("candidate", candidate_expression);
    const traced_cut traced = reader.read_cut(
        cut{.expression = relay_expression.get(), .root = applied, .frontier = {relayed_selector, relayed_value}});
    // One cut row for each evaluation of relay, each on all three samples.
    ASSERT_EQ(traced.rows.size(), 2u);
    EXPECT_EQ(traced.rows[0].interior_steps, 13u);
    EXPECT_EQ(traced.rows[1].interior_steps, 4u);
    std::optional<replacement> fitted = candidate_fitting.fit_candidate(traced, candidate);
    ASSERT_TRUE(fitted.has_value());
    sut.replace_cut(std::move(fitted.value()));
    EXPECT_EQ(slack_sum(), 7u);
    expect_trace_is_fresh();
    expect_reach_is_fresh();
}

TEST_F(CutReplacerIntegrationTest, ACandidateOneStepOverWhatATraceRecordsRowsFreeTogetherIsRefused) {
    // The same model with a budget of 23; a candidate of 9 steps a row takes 18 where 17 are freed.
    step_budget = 23;
    const expression_t increment_expression = make_expression(1);
    increment_expression->roots = {call(*increment_expression, exclusive_or,
                                        {param(*increment_expression, 0), call(*increment_expression, one, {})})};
    const definition_t increment = definitions.make_definition("increment", increment_expression);
    const expression_t slow_expression = make_expression(1);
    node_id value =
        call(*slow_expression, exclusive_or, {param(*slow_expression, 0), call(*slow_expression, one, {})});
    for (size_t count = 0; count < 3; ++count)
        value = call(*slow_expression, first,
                     {value, call(*slow_expression, exclusive_or,
                                  {param(*slow_expression, 0), call(*slow_expression, one, {})})});
    slow_expression->roots = {value};
    const definition_t slow = definitions.make_definition("slow", slow_expression);
    on_true = slow;
    on_false = increment;
    const expression_t relay_expression = make_expression(2);
    const node_id relayed_selector = param(*relay_expression, 0);
    const node_id relayed_value = param(*relay_expression, 1);
    const node_id applied = call(*relay_expression, apply, {relayed_selector, relayed_value});
    relay_expression->roots = {applied};
    const definition_t relay = definitions.make_definition("relay", relay_expression);
    const expression_t e = make_expression(1);
    e->roots = {call(*e, first, {call(*e, relay, {call(*e, one, {}), param(*e, 0)}),
                                 call(*e, relay, {call(*e, zero, {}), param(*e, 0)})})};
    trace_model(e, {true});

    // candidate(s, x) = first(first(first(x ^ 1, one), one), one): 9 steps with its call.
    const expression_t candidate_expression = make_expression(2);
    node_id result = call(*candidate_expression, exclusive_or,
                          {param(*candidate_expression, 1), call(*candidate_expression, one, {})});
    for (size_t count = 0; count < 3; ++count)
        result = call(*candidate_expression, first, {result, call(*candidate_expression, one, {})});
    candidate_expression->roots = {result};
    const definition_t candidate = definitions.make_definition("candidate", candidate_expression);
    EXPECT_FALSE(candidate_fitting
                     .fit_candidate(reader.read_cut(cut{.expression = relay_expression.get(),
                                                        .root = applied,
                                                        .frontier = {relayed_selector, relayed_value}}),
                                    candidate)
                     .has_value());
    expect_trace_is_fresh();
    expect_reach_is_fresh();
}

TEST_F(CutReplacerIntegrationTest, AWriteGivesTheNewCallAndSixLevelsAboveItTheMostHeatAndLeavesTheRestAtTheLeast) {
    // model(x) = ((x ^ 1) ^ 1) ... ^ 1, nine xors deep; the innermost xor is cut, keeping x as an edge, and
    // candidate(a, b) = a ^ 1 takes its place. Nine flips: the model is not x.
    const expression_t e = make_expression(1);
    const node_id x = param(*e, 0);
    const node_id innermost = call(*e, exclusive_or, {x, call(*e, one, {})});
    std::vector<node_id> above;
    std::vector<node_id> ones_above;
    node_id below = innermost;
    for (size_t level = 0; level < 8; ++level) {
        ones_above.push_back(call(*e, one, {}));
        below = call(*e, exclusive_or, {below, ones_above.back()});
        above.push_back(below);
    }
    e->roots = {below};
    trace_model(e, {true});
    for (size_t index = 0; index < reach.get_node_count(); ++index)
        ASSERT_EQ(reach.get_heat(reach.get_node(index).second), k_core_min_heat);

    const expression_t candidate_expression = make_expression(2);
    candidate_expression->roots = {call(*candidate_expression, exclusive_or,
                                        {param(*candidate_expression, 0), call(*candidate_expression, one, {})})};
    const definition_t candidate = definitions.make_definition("candidate", candidate_expression);
    const traced_cut traced = reader.read_cut(cut{.expression = e.get(), .root = innermost, .frontier = {x}});
    std::optional<replacement> fitted = candidate_fitting.fit_candidate(traced, candidate);
    ASSERT_TRUE(fitted.has_value());
    sut.replace_cut(std::move(fitted.value()));

    const node_id placed = std::get<node::call>(e->nodes.at(above.front()).content).children.front();
    EXPECT_EQ(std::get<node::call>(e->nodes.at(placed).content).definition, candidate);
    EXPECT_EQ(reach.get_heat(placed), k_core_max_heat);
    for (size_t level = 0; level < 6; ++level)
        EXPECT_EQ(reach.get_heat(above[level]), k_core_max_heat) << "level " << level + 1;
    EXPECT_EQ(reach.get_heat(above[6]), k_core_min_heat);
    EXPECT_EQ(reach.get_heat(above[7]), k_core_min_heat);
    EXPECT_EQ(reach.get_heat(x), k_core_min_heat);
    for (const node_id sibling : ones_above)
        EXPECT_EQ(reach.get_heat(sibling), k_core_min_heat);
    for (const node_id child : std::get<node::call>(e->nodes.at(placed).content).children)
        EXPECT_EQ(reach.get_heat(child), k_core_min_heat);
    expect_trace_is_fresh();
    expect_reach_is_fresh();
}

TEST_F(CutReplacerIntegrationTest, ACutInAHelperRunOnSomeRowsOfEachCallIsReplacedOnThoseRows) {
    // model(x) = apply(x, x), where apply runs increment(y) = y ^ 1 on either side: once on the rows where x holds,
    // once on the row where it does not. The cut in increment has a row for each of those evaluations, each holding
    // its own rows alone; candidate(a, b) = b ^ 1 takes its place in both.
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
    ASSERT_EQ(count_evaluations(increment_expression), 2u);

    const expression_t candidate_expression = make_expression(2);
    candidate_expression->roots = {call(*candidate_expression, exclusive_or,
                                        {param(*candidate_expression, 1), call(*candidate_expression, one, {})})};
    const definition_t candidate = definitions.make_definition("candidate", candidate_expression);
    const traced_cut traced =
        reader.read_cut(cut{.expression = increment_expression.get(), .root = flipped, .frontier = {y}});
    ASSERT_EQ(traced.rows.size(), 2u);
    EXPECT_EQ(traced.rows[0].seen.inputs, (columns{.row_count = 2, .bits = {bit_column::pack({true, true}),
                                                                            bit_column::pack({true, true})}}));
    EXPECT_EQ(traced.rows[0].seen.output, bit_column::pack({false, false}));
    EXPECT_EQ(traced.rows[1].seen.inputs, (columns{.row_count = 1, .bits = {bit_column::pack({false}),
                                                                            bit_column::pack({false})}}));
    EXPECT_EQ(traced.rows[1].seen.output, bit_column::pack({true}));
    std::optional<replacement> fitted = candidate_fitting.fit_candidate(traced, candidate);
    ASSERT_TRUE(fitted.has_value());
    const size_t slack_before = slack_sum();
    sut.replace_cut(std::move(fitted.value()));
    // Each evaluation frees two steps and spends three; both count against every row of the one counter.
    EXPECT_EQ(slack_sum(), slack_before - 2);
    EXPECT_EQ(count_evaluations(increment_expression), 2u);
    EXPECT_EQ(count_evaluations(candidate_expression), 2u);
    expect_trace_is_fresh();
    expect_reach_is_fresh();
}
