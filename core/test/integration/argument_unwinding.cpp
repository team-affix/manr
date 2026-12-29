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
using column_t = bit_column;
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
using syntax_inliner_t = syntax_inliner<id_maker_t, node_replacer_t, node_indexer_t, node_unindexer_t,
                                        neighbourhood_warmer_t>;
using call_inliner_t = call_inliner<syntax_inliner_t, trace, evaluation_finder, record_inliner, step_counter,
                                    trace, trace>;
using cut_copier_t = cut_copier<id_maker_t, definition_maker_t>;
using syntax_extractor_t = syntax_extractor<cut_copier_t, syntax_replacer_t>;
using record_extractor_t = record_extractor<record_replacer>;
using cut_extractor_t = cut_extractor<region_finder, signature_finder, trace, evaluation_finder, row_reader_t,
                                      slack_finder_t, syntax_extractor_t, record_extractor_t, trace, trace>;

// Argument unwinding on the columnar trace, with every real component: a helper's context holds the rows of every
// call of it, each call's rows as one evaluation; a write that removes a call takes that call's evaluations out, and
// everything evaluated under them, so the helper's cuts see only the rows of the calls left. The model is
//     y = or(h(x0, x1), h(x2, x0)),  h(a, b) = and(a, g(b)),  g(c) = not(c)
// on ten rows whose bits differ from row to row (two of them repeat others), so a column landing on the wrong node,
// row or call shows. Declared in dependency order.
struct ArgumentUnwindingIntegrationTest : public ::testing::Test {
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
    sample_transposer sample_transposing;
    sample_fitter sample_fitting;
    column_fitter column_fitting;
    trace kept;
    model_tracer_t tracer{sample_transposing, sample_fitting, kept, kept};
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
    cut_extractor_t extractor{regions, signatures, kept, evaluations, rows, slacks, syntax_extracting,
                              record_extracting, kept, kept};

    definition_t conjunction = primitives.make_primitive(
        "and", 2, [this](record&, size_t&, const columns& arguments) {
            std::vector<bool> given(arguments.row_count);
            for (size_t row = 0; row < arguments.row_count; ++row)
                given[row] = bit_reading.read_bit(arguments.bits[0], row)
                             && bit_reading.read_bit(arguments.bits[1], row);
            return bit_column::pack(given);
        });
    definition_t disjunction = primitives.make_primitive(
        "or", 2, [this](record&, size_t&, const columns& arguments) {
            std::vector<bool> given(arguments.row_count);
            for (size_t row = 0; row < arguments.row_count; ++row)
                given[row] = bit_reading.read_bit(arguments.bits[0], row)
                             || bit_reading.read_bit(arguments.bits[1], row);
            return bit_column::pack(given);
        });
    definition_t negation = primitives.make_primitive(
        "not", 1, [this](record&, size_t&, const columns& arguments) {
            std::vector<bool> given(arguments.row_count);
            for (size_t row = 0; row < arguments.row_count; ++row)
                given[row] = !bit_reading.read_bit(arguments.bits[0], row);
            return bit_column::pack(given);
        });

    // The inputs, by row: (x0, x1, x2).
    std::vector<std::vector<bool>> inputs{{false, false, false}, {true, false, false}, {false, true, false},
                                          {true, true, false},   {false, false, true},  {true, false, true},
                                          {false, true, true},   {true, true, true},    {true, false, false},
                                          {false, true, true}};
    std::vector<sample> samples;

    // g(c) = not(c)
    expression_t g_expression = make_expression(1);
    node_id g_root;
    definition_t g;
    // h(a, b) = and(a, g(b))
    expression_t h_expression = make_expression(2);
    node_id h_root;
    node_id h_a;
    node_id h_g_call;
    definition_t h;
    // y = or(h(x0, x1), h(x2, x0))
    expression_t model_expression = make_expression(3);
    node_id model_root;
    node_id first_call;
    node_id second_call;
    node_id second_x2;
    node_id second_x0;
    definition_t model;

    void SetUp() override {
        g_root = call(*g_expression, negation, {param(*g_expression, 0)});
        g_expression->roots = {g_root};
        g = definitions.make_definition("g", g_expression);
        h_a = param(*h_expression, 0);
        h_g_call = call(*h_expression, g, {param(*h_expression, 1)});
        h_root = call(*h_expression, conjunction, {h_a, h_g_call});
        h_expression->roots = {h_root};
        h = definitions.make_definition("h", h_expression);
        first_call = call(*model_expression, h, {param(*model_expression, 0), param(*model_expression, 1)});
        second_x2 = param(*model_expression, 2);
        second_x0 = param(*model_expression, 0);
        second_call = call(*model_expression, h, {second_x2, second_x0});
        model_root = call(*model_expression, disjunction, {first_call, second_call});
        model_expression->roots = {model_root};
        model = definitions.make_definition("model", model_expression);
        for (const std::vector<bool>& row : inputs) {
            const bool first = row[0] && !row[1];
            const bool second = row[2] && !row[0];
            samples.push_back(sample{.inputs = row, .outputs = {first || second}});
        }
        ASSERT_TRUE(tracer.trace_model(*model, samples, step_budget));
        model_indexing.index_model(*model_expression);
    }

    static expression_t make_expression(size_t parameter_count) {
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
    // Input `index` of every row, as a column.
    column_t input_column(size_t index) const {
        std::vector<bool> made;
        for (const std::vector<bool>& row : inputs)
            made.push_back(row[index]);
        return bit_column::pack(made);
    }
    column_t negated(const column_t& given) const {
        std::vector<bool> made;
        for (size_t row = 0; row < given.row_count; ++row)
            made.push_back(!bit_reading.read_bit(given, row));
        return bit_column::pack(made);
    }
    column_t both(const column_t& left, const column_t& right) const {
        std::vector<bool> made;
        for (size_t row = 0; row < left.row_count; ++row)
            made.push_back(bit_reading.read_bit(left, row) && bit_reading.read_bit(right, row));
        return bit_column::pack(made);
    }
    // The input columns of each cut row, then its output, in the order the cut rows come.
    static std::vector<std::pair<std::vector<column_t>, column_t>> seen_columns(const traced_cut& traced) {
        std::vector<std::pair<std::vector<column_t>, column_t>> seen;
        for (const cut_row& row : traced.rows) {
            EXPECT_EQ(row.seen.inputs.row_count, row.seen.output.row_count);
            seen.emplace_back(row.seen.inputs.bits, row.seen.output);
        }
        return seen;
    }
    size_t count_evaluations(const expression* e) {
        size_t count = 0;
        for (record& root : kept.get_records())
            count += evaluations.find_evaluations(root, e, {}).size();
        return count;
    }
    // Writes `candidate` in the cut's place after fitting it, as the candidate writer would before inlining.
    void replace(const cut& replaced, const definition_t& candidate) {
        const traced_cut traced = reader.read_cut(replaced);
        std::optional<replacement> fitted = candidate_fitting.fit_candidate(traced, candidate);
        ASSERT_TRUE(fitted.has_value());
        replacer.replace_cut(std::move(fitted.value()));
    }
    // The kept trace must be what tracing the model afresh on the same samples gives: record for record, the same
    // output columns, steps, evaluations (expression, argument columns, owners) and node IDs; and each root's kept
    // step total must be a fresh count of it.
    void expect_trace_is_fresh() {
        trace fresh;
        model_tracer_t fresh_tracer{sample_transposing, sample_fitting, fresh, fresh};
        ASSERT_TRUE(fresh_tracer.trace_model(*model, samples, kept.get_budget()));
        ASSERT_EQ(kept.get_records().size(), fresh.get_records().size());
        for (size_t index = 0; index < fresh.get_records().size(); ++index) {
            const record& kept_root = kept.get_records()[index];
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
                ASSERT_EQ(kept_evaluation.expression.get(), fresh_evaluation.expression.get());
                EXPECT_EQ(kept_evaluation.arguments, fresh_evaluation.arguments);
                EXPECT_EQ(kept_evaluation.owners, fresh_evaluation.owners);
                ASSERT_EQ(kept_evaluation.records.size(), fresh_evaluation.records.size());
                auto kept_entry = kept_evaluation.records.begin();
                for (const auto& [id, fresh_entry] : fresh_evaluation.records) {
                    ASSERT_EQ(kept_entry->first, id);
                    pending.emplace_back(&kept_entry->second, &fresh_entry);
                    ++kept_entry;
                }
            }
        }
    }
};

}

TEST_F(ArgumentUnwindingIntegrationTest, TheModelIsTracedOnceForEveryRowAndFresh) {
    ASSERT_EQ(kept.get_records().size(), 1u);
    const record& root = kept.get_records().front();
    std::vector<bool> expected;
    for (const sample& seen : samples)
        expected.push_back(seen.outputs.front());
    EXPECT_EQ(root.outputs, bit_column::pack(expected));
    // Per row: the model's call, or, two calls of h, each with and and a call of g, which calls not.
    EXPECT_EQ(kept.get_steps(root), 1u + 1u + 2u * (1u + 1u + 1u + 1u));
    expect_trace_is_fresh();
}

TEST_F(ArgumentUnwindingIntegrationTest, ACutInAHelperSeesTheRowsOfEveryCallOfIt) {
    const traced_cut traced = reader.read_cut(cut{.expression = h_expression.get(), .root = h_root, .frontier = {}});
    // One cut row per call of h, each holding all ten rows; the cut reads h's arguments.
    const column_t x0 = input_column(0);
    const column_t x1 = input_column(1);
    const column_t x2 = input_column(2);
    const std::vector<std::pair<std::vector<column_t>, column_t>> expected{
        {{x0, x1}, both(x0, negated(x1))}, {{x2, x0}, both(x2, negated(x0))}};
    EXPECT_EQ(seen_columns(traced), expected);
}

TEST_F(ArgumentUnwindingIntegrationTest, ACutInAHelperOfAHelperSeesTheRowsOfEveryCallBelowEveryCall) {
    const traced_cut traced = reader.read_cut(cut{.expression = g_expression.get(), .root = g_root, .frontier = {}});
    const column_t x0 = input_column(0);
    const column_t x1 = input_column(1);
    const std::vector<std::pair<std::vector<column_t>, column_t>> expected{{{x1}, negated(x1)},
                                                                           {{x0}, negated(x0)}};
    EXPECT_EQ(seen_columns(traced), expected);
}

TEST_F(ArgumentUnwindingIntegrationTest, ReplacingOneCallOfAHelperUnwindsItsRowsFromTheHelpersContexts) {
    // h(x2, x0) becomes and(x2, not(x0)), with no call of h: its evaluation of h, and g's under it, go.
    const expression_t candidate_expression = make_expression(2);
    candidate_expression->roots = {
        call(*candidate_expression, conjunction,
             {param(*candidate_expression, 0),
              call(*candidate_expression, negation, {param(*candidate_expression, 1)})})};
    replace(cut{.expression = model_expression.get(), .root = second_call, .frontier = {second_x2, second_x0}},
            definitions.make_definition("candidate", candidate_expression));

    EXPECT_EQ(count_evaluations(h_expression.get()), 1u);
    EXPECT_EQ(count_evaluations(g_expression.get()), 1u);
    const column_t x0 = input_column(0);
    const column_t x1 = input_column(1);
    const std::vector<std::pair<std::vector<column_t>, column_t>> h_expected{{{x0, x1}, both(x0, negated(x1))}};
    EXPECT_EQ(seen_columns(reader.read_cut(cut{.expression = h_expression.get(), .root = h_root, .frontier = {}})),
              h_expected);
    const std::vector<std::pair<std::vector<column_t>, column_t>> g_expected{{{x1}, negated(x1)}};
    EXPECT_EQ(seen_columns(reader.read_cut(cut{.expression = g_expression.get(), .root = g_root, .frontier = {}})),
              g_expected);
    expect_trace_is_fresh();
}

TEST_F(ArgumentUnwindingIntegrationTest, ReplacingEveryCallOfAHelperLeavesItAndItsHelpersNoRows) {
    // The whole model becomes or(and(x0, not(x1)), and(x2, not(x0))), with no call of h.
    const expression_t candidate_expression = make_expression(3);
    const auto clause = [&](size_t kept_input, size_t negated_input) {
        return call(*candidate_expression, conjunction,
                    {param(*candidate_expression, kept_input),
                     call(*candidate_expression, negation, {param(*candidate_expression, negated_input)})});
    };
    const node_id first_clause = clause(0, 1);
    const node_id second_clause = clause(2, 0);
    candidate_expression->roots = {call(*candidate_expression, disjunction, {first_clause, second_clause})};
    replace(cut{.expression = model_expression.get(), .root = model_root, .frontier = {}},
            definitions.make_definition("candidate", candidate_expression));

    EXPECT_EQ(count_evaluations(h_expression.get()), 0u);
    EXPECT_EQ(count_evaluations(g_expression.get()), 0u);
    EXPECT_TRUE(reader.read_cut(cut{.expression = h_expression.get(), .root = h_root, .frontier = {}}).rows.empty());
    EXPECT_TRUE(reader.read_cut(cut{.expression = g_expression.get(), .root = g_root, .frontier = {}}).rows.empty());
    expect_trace_is_fresh();
}

TEST_F(ArgumentUnwindingIntegrationTest, ReplacingInsideAHelperRewritesTheRowsOfEveryCallOfIt) {
    // In h, g(b) becomes not(b): g is no longer called below either call of h.
    const expression_t candidate_expression = make_expression(1);
    candidate_expression->roots = {
        call(*candidate_expression, negation, {param(*candidate_expression, 0)})};
    const node_id g_argument = std::get<node::call>(h_expression->nodes.at(h_g_call).content).children.front();
    replace(cut{.expression = h_expression.get(), .root = h_g_call, .frontier = {g_argument}},
            definitions.make_definition("candidate", candidate_expression));

    EXPECT_EQ(count_evaluations(h_expression.get()), 2u);
    EXPECT_EQ(count_evaluations(g_expression.get()), 0u);
    expect_trace_is_fresh();
}

TEST_F(ArgumentUnwindingIntegrationTest, InliningOneCallOfAHelperMovesItsColumnsIntoTheCaller) {
    ASSERT_TRUE(inliner.try_inline_call(*model_expression, first_call));

    EXPECT_EQ(count_evaluations(h_expression.get()), 1u);
    // g is still called twice: once inlined into the model, once below the call of h left.
    EXPECT_EQ(count_evaluations(g_expression.get()), 2u);
    const column_t x0 = input_column(0);
    const column_t x2 = input_column(2);
    const std::vector<std::pair<std::vector<column_t>, column_t>> h_expected{{{x2, x0}, both(x2, negated(x0))}};
    EXPECT_EQ(seen_columns(reader.read_cut(cut{.expression = h_expression.get(), .root = h_root, .frontier = {}})),
              h_expected);
    expect_trace_is_fresh();
}

TEST_F(ArgumentUnwindingIntegrationTest, InliningACallWhoseArgumentIsReadTwiceCopiesTheWholeColumn) {
    // k(a) = and(a, a). The model becomes candidate(x0, x1, x2) = or(k(x0), h(x2, x0)), which agrees with it wherever
    // x0 and x1 are not both true, so the model is traced on those rows only. Inlining the candidate, then k, reads x0
    // twice: the second read is a copy of the param, and its record a copy of x0's whole column.
    const expression_t k_expression = make_expression(1);
    k_expression->roots = {call(*k_expression, conjunction, {param(*k_expression, 0), param(*k_expression, 0)})};
    const definition_t k = definitions.make_definition("k", k_expression);
    const expression_t candidate_expression = make_expression(3);
    const node_id k_call = call(*candidate_expression, k, {param(*candidate_expression, 0)});
    const node_id h_call = call(*candidate_expression, h,
                                {param(*candidate_expression, 2), param(*candidate_expression, 0)});
    candidate_expression->roots = {call(*candidate_expression, disjunction, {k_call, h_call})};
    samples.clear();
    std::vector<std::vector<bool>> traced_inputs;
    for (const std::vector<bool>& row : inputs) {
        if (row[0] && row[1]) continue;
        traced_inputs.push_back(row);
        samples.push_back(sample{.inputs = row, .outputs = {(row[0] && !row[1]) || (row[2] && !row[0])}});
    }
    ASSERT_TRUE(tracer.trace_model(*model, samples, step_budget));
    replace(cut{.expression = model_expression.get(), .root = model_root, .frontier = {}},
            definitions.make_definition("candidate", candidate_expression));
    ASSERT_TRUE(inliner.try_inline_call(*model_expression, model_expression->roots.front()));
    std::optional<node_id> placed_k;
    for (const auto& [id, placed] : model_expression->nodes) {
        const node::call* const placed_call = std::get_if<node::call>(&placed.content);
        if (placed_call != nullptr && placed_call->definition == k) placed_k = id;
    }
    ASSERT_TRUE(placed_k.has_value());
    ASSERT_TRUE(inliner.try_inline_call(*model_expression, placed_k.value()));

    EXPECT_EQ(count_evaluations(k_expression.get()), 0u);
    const node::call& conjoined = std::get<node::call>(
        model_expression->nodes.at(std::get<node::call>(model_expression->nodes.at(model_expression->roots.front())
                                                             .content)
                                       .children.front())
            .content);
    ASSERT_EQ(conjoined.children.size(), 2u);
    EXPECT_NE(conjoined.children[0], conjoined.children[1]);
    std::vector<bool> x0_bits;
    for (const std::vector<bool>& row : traced_inputs)
        x0_bits.push_back(row[0]);
    const column_t x0 = bit_column::pack(x0_bits);
    const evaluation& model_evaluation = *kept.get_records().front().evaluations.front();
    EXPECT_EQ(model_evaluation.records.at(conjoined.children[0]).outputs, x0);
    EXPECT_EQ(model_evaluation.records.at(conjoined.children[1]).outputs, x0);
    expect_trace_is_fresh();
}

TEST_F(ArgumentUnwindingIntegrationTest, ExtractingACutMakesAHelperEvaluationOnItsInputColumns) {
    // or(h(x0, x1), h(x2, x0)) keeps both calls of h as edges: the helper gets their output columns as arguments.
    const definition_t extracted = extractor.try_extract_cut(
        cut{.expression = model_expression.get(), .root = model_root, .frontier = {first_call, second_call}},
        "extracted");
    ASSERT_NE(extracted, nullptr);

    ASSERT_EQ(count_evaluations(extracted->expression.get()), 1u);
    evaluation* const made = evaluations.find_evaluations(kept.get_records().front(),
                                                          extracted->expression.get(), {}).front();
    const column_t x0 = input_column(0);
    const column_t x1 = input_column(1);
    const column_t x2 = input_column(2);
    EXPECT_EQ(made->arguments, (columns{.row_count = inputs.size(),
                                        .bits = {both(x0, negated(x1)), both(x2, negated(x0))}}));
    EXPECT_EQ(count_evaluations(h_expression.get()), 2u);
    expect_trace_is_fresh();
}

TEST_F(ArgumentUnwindingIntegrationTest, ExtractingACutThatHoldsACallTakesItsEvaluationsAlong) {
    // h(x2, x0) itself, with its params inside: the helper reads the model's arguments and calls h.
    const definition_t extracted = extractor.try_extract_cut(
        cut{.expression = model_expression.get(), .root = second_call, .frontier = {}}, "extracted");
    ASSERT_NE(extracted, nullptr);

    EXPECT_EQ(count_evaluations(extracted->expression.get()), 1u);
    EXPECT_EQ(count_evaluations(h_expression.get()), 2u);
    EXPECT_EQ(count_evaluations(g_expression.get()), 2u);
    expect_trace_is_fresh();
}

TEST_F(ArgumentUnwindingIntegrationTest, ExtractingThenInliningBackRestoresTheTrace) {
    const definition_t extracted = extractor.try_extract_cut(
        cut{.expression = model_expression.get(), .root = model_root, .frontier = {first_call, second_call}},
        "extracted");
    ASSERT_NE(extracted, nullptr);
    const node_id placed = model_expression->roots.front();
    ASSERT_TRUE(inliner.try_inline_call(*model_expression, placed));

    EXPECT_EQ(count_evaluations(extracted->expression.get()), 0u);
    EXPECT_EQ(count_evaluations(h_expression.get()), 2u);
    expect_trace_is_fresh();
}

TEST_F(ArgumentUnwindingIntegrationTest, ACandidateThatDisagreesOnOneRowOfOneCallIsRefusedAndNothingChanges) {
    // or(and(a, not(b)), and(not(a), not(b))) agrees with h except where a and b are both false, which the first call
    // of h sees on row 0 (x0 and x1 false): one disagreeing row of one call is enough to refuse it.
    const expression_t candidate_expression = make_expression(2);
    const node_id a = param(*candidate_expression, 0);
    const node_id b = param(*candidate_expression, 1);
    const node_id neither = call(*candidate_expression, conjunction,
                                 {call(*candidate_expression, negation, {param(*candidate_expression, 0)}),
                                  call(*candidate_expression, negation, {param(*candidate_expression, 1)})});
    candidate_expression->roots = {call(
        *candidate_expression, disjunction,
        {call(*candidate_expression, conjunction, {a, call(*candidate_expression, negation, {b})}), neither})};
    const traced_cut traced = reader.read_cut(cut{.expression = h_expression.get(), .root = h_root, .frontier = {}});
    EXPECT_FALSE(candidate_fitting.fit_candidate(traced, definitions.make_definition("candidate",
                                                                                     candidate_expression))
                     .has_value());
    expect_trace_is_fresh();
}
