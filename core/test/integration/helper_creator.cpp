#include <cstddef>
#include <deque>
#include <memory>
#include <optional>
#include <set>
#include <utility>
#include <variant>
#include <vector>
#include <gmock/gmock.h>
#include <gtest/gtest.h>
#include "infrastructure/bit_reader.hpp"
#include "infrastructure/call_inliner.hpp"
#include "infrastructure/candidate_fitter.hpp"
#include "infrastructure/column_fitter.hpp"
#include "infrastructure/candidate_writer.hpp"
#include "infrastructure/cut_copier.hpp"
#include "infrastructure/cut_extractor.hpp"
#include "infrastructure/cut_index.hpp"
#include "infrastructure/cut_indexer.hpp"
#include "infrastructure/cut_reader.hpp"
#include "infrastructure/cut_replacer.hpp"
#include "infrastructure/cycle_detector.hpp"
#include "infrastructure/definition_maker.hpp"
#include "infrastructure/evaluation_finder.hpp"
#include "infrastructure/helper_creator.hpp"
#include "infrastructure/id_maker.hpp"
#include "infrastructure/model_indexer.hpp"
#include "infrastructure/model_tracer.hpp"
#include "infrastructure/name_maker.hpp"
#include "infrastructure/neighbourhood_warmer.hpp"
#include "infrastructure/node_indexer.hpp"
#include "infrastructure/node_replacer.hpp"
#include "infrastructure/node_unindexer.hpp"
#include "infrastructure/partner_finder.hpp"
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
#include "infrastructure/term_writer.hpp"
#include "infrastructure/trace.hpp"
#include "infrastructure/tracing_evaluator.hpp"
#include "infrastructure/wired_call_maker.hpp"

namespace {

using ::testing::_;
using ::testing::NiceMock;
using ::testing::Return;

// Drawing cuts at random is outside the slice: each test says which cuts are made, in order.
struct MockMakeCut {
    MOCK_METHOD(std::optional<cut>, make_cut, (expression&));
};
// Drawing wirings at random is outside the slice too: a cut of two inputs keeps both wirings and draws none.
struct MockDraw {
    MOCK_METHOD(size_t, draw, (size_t));
};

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
using syntax_replacer_t = syntax_replacer<id_maker, node_replacer_t, node_indexer_t, node_unindexer_t,
                                          neighbourhood_warmer_t>;
using cut_replacer_t = cut_replacer<syntax_replacer_t, record_replacer, step_counter, trace, trace>;
using cut_copier_t = cut_copier<id_maker, definition_maker_t>;
using syntax_extractor_t = syntax_extractor<cut_copier_t, syntax_replacer_t>;
using record_extractor_t = record_extractor<record_replacer>;
using cut_extractor_t = cut_extractor<region_finder, signature_finder, trace, evaluation_finder, row_reader_t,
                                      slack_finder_t, syntax_extractor_t, record_extractor_t, trace, trace>;
using syntax_inliner_t =
    syntax_inliner<id_maker, node_replacer_t, node_indexer_t, node_unindexer_t, neighbourhood_warmer_t>;
using call_inliner_t =
    call_inliner<syntax_inliner_t, trace, evaluation_finder, record_inliner, step_counter, trace, trace>;
using candidate_writer_t = candidate_writer<candidate_fitter_t, cut_replacer_t, call_inliner_t>;
using term_writer_t = term_writer<id_maker>;
using wired_call_maker_t = wired_call_maker<term_writer_t, definition_maker_t, name_maker>;
using cut_indexer_t = cut_indexer<cut_index, cut_index, NiceMock<MockDraw>>;
using partner_finder_t = partner_finder<cut_index, cut_index, reach_store, region_finder, signature_finder,
                                        cut_copier_t, name_maker>;
using helper_creator_t = helper_creator<NiceMock<MockMakeCut>, cut_reader_t, partner_finder_t, cut_indexer_t,
                                        cut_extractor_t, wired_call_maker_t, candidate_writer_t, name_maker>;
using cuts_t = std::deque<wired_cut>;

// Creating a helper two places share with every real component but the cut maker and the draw: keeping a cut in the
// cut index under each wiring of its inputs, finding it there, so wired, as a later cut's partner by the later cut's
// seen rows, extracting it and writing a call of the helper, so wired, over the later cut, then inlining the wiring
// definition's call. Declared in dependency order.
struct HelperCreatorIntegrationTest : public ::testing::Test {
    size_t step_budget = 60;

    id_maker ids;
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
    call_inliner_t call_inlining{syntax_inlining, kept, evaluations, record_inlining, steps, kept, kept};
    candidate_writer_t writer{candidate_fitting, replacer, call_inlining};
    term_writer_t term_writing{ids};
    cut_copier_t cut_copying{ids, definitions};
    syntax_extractor_t syntax_extracting{cut_copying, syntax_replacing};
    record_extractor_t record_extracting{record_replacing};
    cut_extractor_t extractor{regions, signatures, kept, evaluations, rows, slacks, syntax_extracting,
                              record_extracting, kept, kept};
    name_maker names;
    wired_call_maker_t wired_calls{term_writing, definitions, names};
    cut_index index;
    NiceMock<MockDraw> draw;
    cut_indexer_t indexer{index, index, draw};
    partner_finder_t partners{index, index, reach, regions, signatures, cut_copying, names};
    NiceMock<MockMakeCut> make_cut;
    helper_creator_t sut{make_cut, reader, partners, indexer, extractor, wired_calls, writer, names};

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
    definition_t both = primitives.make_primitive("and", 2, [this](record&, size_t&, const columns& arguments) {
        bits_t outputs(arguments.row_count);
        for (size_t row = 0; row < arguments.row_count; ++row)
            outputs[row] = bit_reading.read_bit(arguments.bits[0], row) && bit_reading.read_bit(arguments.bits[1], row);
        return bit_column::pack(outputs);
    });
    definition_t negate = primitives.make_primitive("not", 1, [this](record&, size_t&, const columns& arguments) {
        bits_t outputs(arguments.row_count);
        for (size_t row = 0; row < arguments.row_count; ++row)
            outputs[row] = !bit_reading.read_bit(arguments.bits[0], row);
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

    // A cut's entries in the index, both wirings of its two inputs, the inputs in order first.
    static cuts_t entries_of(const cut& indexed) {
        return cuts_t{wired_cut{.cut = indexed, .wiring = {0, 1}}, wired_cut{.cut = indexed, .wiring = {1, 0}}};
    }
    static cuts_t entries_of_both(const cut& newer, const cut& older) {
        cuts_t both_entries = entries_of(newer);
        for (const wired_cut& entry : entries_of(older))
            both_entries.push_back(entry);
        return both_entries;
    }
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
    // Makes the model and traces it on the samples as they are, outputs included.
    void trace_model_on_samples(const expression_t& e) {
        model = definitions.make_definition("model", e);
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


TEST_F(HelperCreatorIntegrationTest, TwoEqualSubtreesBecomeTwoCallsOfOneHelper) {
    // model(x) gives two bits, (x ^ 1) ^ 1 twice. The first tree, down to its x, is drawn first and kept in the index;
    // the second, down to its x, is drawn next and finds it there: helper(a, b) = (a ^ 1) ^ 1 takes both places.
    const expression_t e = make_expression(1);
    const node_id first_x = param(*e, 0);
    const node_id first_root =
        call(*e, exclusive_or, {call(*e, exclusive_or, {first_x, call(*e, one, {})}), call(*e, one, {})});
    const node_id second_x = param(*e, 0);
    const node_id second_root =
        call(*e, exclusive_or, {call(*e, exclusive_or, {second_x, call(*e, one, {})}), call(*e, one, {})});
    e->roots = {first_root, second_root};
    trace_model(e, {false, false});
    const expression before = *e;
    const cut first_cut{.expression = e.get(), .root = first_root, .frontier = {first_x}};
    EXPECT_CALL(make_cut, make_cut(_))
        .WillOnce(Return(first_cut))
        .WillOnce(Return(cut{.expression = e.get(), .root = second_root, .frontier = {second_x}}));

    EXPECT_FALSE(sut.try_create_helper(*e));
    EXPECT_EQ(*e, before);
    // The cut takes its x and, as it holds leaves, the model's argument: two inputs.
    EXPECT_EQ(index.get_cuts(2), entries_of(first_cut));
    EXPECT_TRUE(sut.try_create_helper(*e));
    // helper(x, ·) at each root, over its own x.
    ASSERT_EQ(e->roots.size(), 2u);
    const node::call& first_call = std::get<node::call>(e->nodes.at(e->roots.front()).content);
    const node::call& second_call = std::get<node::call>(e->nodes.at(e->roots.back()).content);
    EXPECT_EQ(first_call.definition, second_call.definition);
    const definition_t helper = first_call.definition;
    ASSERT_NE(helper->expression, nullptr);
    ASSERT_EQ(first_call.children.size(), 2u);
    EXPECT_EQ(first_call.children.front(), first_x);
    ASSERT_EQ(second_call.children.size(), 2u);
    EXPECT_EQ(second_call.children.front(), second_x);
    EXPECT_EQ(e->nodes.size(), 6u);
    EXPECT_EQ(helper->expression->nodes.size(), 5u);
    EXPECT_EQ(reach.get_callers(helper->expression.get()), 2u);
    EXPECT_EQ(reach.get_helpers(), (std::vector<definition_t>{helper}));
    EXPECT_EQ(count_evaluations(helper->expression), 2u);
    EXPECT_TRUE(index.get_cuts(2).empty());
    expect_trace_is_fresh();
    expect_reach_is_fresh();
}

TEST_F(HelperCreatorIntegrationTest, ACutDifferingFromTheDrawnCutOnlyOnRowsItNeverSeesIsItsPartner) {
    // model(x, y) gives x && y as !!(x && y), over x and y, and x as !!first(x, x), over x twice. The second cut only
    // sees equal inputs, (0, 0) and (1, 1), where first and and agree; they differ on (1, 0), which the first cut
    // sees and the second never does. The first is kept in the index; the second finds it there, it is extracted into
    // helper(a, b) = !!(a && b), and a call of it over x and x takes the second's place.
    samples = {sample{.inputs = {false, false}, .outputs = {false, false}},
               sample{.inputs = {true, false}, .outputs = {false, true}},
               sample{.inputs = {false, true}, .outputs = {false, false}},
               sample{.inputs = {true, true}, .outputs = {true, true}}};
    const expression_t e = make_expression(2);
    const node_id first_x = param(*e, 0);
    const node_id first_y = param(*e, 1);
    const node_id first_root = call(*e, negate, {call(*e, negate, {call(*e, both, {first_x, first_y})})});
    const node_id second_x = param(*e, 0);
    const node_id third_x = param(*e, 0);
    const node_id second_root = call(*e, negate, {call(*e, negate, {call(*e, first, {second_x, third_x})})});
    e->roots = {first_root, second_root};
    trace_model_on_samples(e);
    const cut first_cut{.expression = e.get(), .root = first_root, .frontier = {first_x, first_y}};
    EXPECT_CALL(make_cut, make_cut(_))
        .WillOnce(Return(first_cut))
        .WillOnce(Return(cut{.expression = e.get(), .root = second_root, .frontier = {second_x, third_x}}));

    EXPECT_FALSE(sut.try_create_helper(*e));
    EXPECT_EQ(index.get_cuts(2), entries_of(first_cut));
    EXPECT_TRUE(sut.try_create_helper(*e));
    ASSERT_EQ(e->roots.size(), 2u);
    const node::call& first_call = std::get<node::call>(e->nodes.at(e->roots.front()).content);
    const node::call& second_call = std::get<node::call>(e->nodes.at(e->roots.back()).content);
    const definition_t helper = first_call.definition;
    EXPECT_EQ(second_call.definition, helper);
    ASSERT_NE(helper->expression, nullptr);
    EXPECT_EQ(helper->expression->nodes.size(), 5u);
    EXPECT_EQ(first_call.children, (std::vector<node_id>{first_x, first_y}));
    EXPECT_EQ(second_call.children, (std::vector<node_id>{second_x, third_x}));
    EXPECT_EQ(e->nodes.size(), 6u);
    EXPECT_EQ(reach.get_callers(helper->expression.get()), 2u);
    EXPECT_EQ(reach.get_helpers(), (std::vector<definition_t>{helper}));
    EXPECT_EQ(count_evaluations(helper->expression), 2u);
    EXPECT_TRUE(index.get_cuts(2).empty());
    expect_trace_is_fresh();
    expect_reach_is_fresh();
}

TEST_F(HelperCreatorIntegrationTest, ACutWhoseRowsTheKeptCutDisagreesWithFindsNoPartner) {
    // The same two cuts drawn the other way round: !!first(x, x) is kept first, and !!(x && y) sees (1, 0), where
    // first gives 1 and and gives 0, so it finds no partner and is kept too, newest first.
    samples = {sample{.inputs = {false, false}, .outputs = {false, false}},
               sample{.inputs = {true, false}, .outputs = {false, true}},
               sample{.inputs = {false, true}, .outputs = {false, false}},
               sample{.inputs = {true, true}, .outputs = {true, true}}};
    const expression_t e = make_expression(2);
    const node_id first_x = param(*e, 0);
    const node_id first_y = param(*e, 1);
    const node_id first_root = call(*e, negate, {call(*e, negate, {call(*e, both, {first_x, first_y})})});
    const node_id second_x = param(*e, 0);
    const node_id third_x = param(*e, 0);
    const node_id second_root = call(*e, negate, {call(*e, negate, {call(*e, first, {second_x, third_x})})});
    e->roots = {first_root, second_root};
    trace_model_on_samples(e);
    const expression before = *e;
    const cut first_cut{.expression = e.get(), .root = first_root, .frontier = {first_x, first_y}};
    const cut second_cut{.expression = e.get(), .root = second_root, .frontier = {second_x, third_x}};
    EXPECT_CALL(make_cut, make_cut(_)).WillOnce(Return(second_cut)).WillOnce(Return(first_cut));

    EXPECT_FALSE(sut.try_create_helper(*e));
    EXPECT_FALSE(sut.try_create_helper(*e));
    EXPECT_EQ(*e, before);
    EXPECT_TRUE(reach.get_helpers().empty());
    EXPECT_EQ(index.get_cuts(2), entries_of_both(first_cut, second_cut));
    expect_trace_is_fresh();
    expect_reach_is_fresh();
}

TEST_F(HelperCreatorIntegrationTest, ACutWithNoPartnerIsKeptInTheIndexAndChangesNothing) {
    const expression_t e = make_expression(1);
    const node_id x = param(*e, 0);
    const node_id root = call(*e, exclusive_or, {call(*e, exclusive_or, {x, call(*e, one, {})}), call(*e, one, {})});
    e->roots = {root};
    trace_model(e, {false});
    const expression before = *e;
    const cut drawn{.expression = e.get(), .root = root, .frontier = {x}};
    EXPECT_CALL(make_cut, make_cut(_)).WillOnce(Return(drawn));

    EXPECT_FALSE(sut.try_create_helper(*e));
    EXPECT_EQ(*e, before);
    EXPECT_TRUE(reach.get_helpers().empty());
    EXPECT_EQ(index.get_cuts(2), entries_of(drawn));
    EXPECT_TRUE(index.get_cuts(1).empty());
    expect_trace_is_fresh();
    expect_reach_is_fresh();
}

TEST_F(HelperCreatorIntegrationTest, TwoCutsThatDisagreeAreNeverPaired) {
    // model(x) gives two bits, (x ^ 1) ^ 1 and ((x ^ 1) ^ 1) ^ 1: the second tree, down to its x, flips x once more
    // than the first, so the first's copy disagrees with every row the second sees, and both are kept.
    const expression_t e = make_expression(1);
    const node_id first_x = param(*e, 0);
    const node_id first_root =
        call(*e, exclusive_or, {call(*e, exclusive_or, {first_x, call(*e, one, {})}), call(*e, one, {})});
    const node_id second_x = param(*e, 0);
    const node_id second_root = call(
        *e, exclusive_or,
        {call(*e, exclusive_or, {call(*e, exclusive_or, {second_x, call(*e, one, {})}), call(*e, one, {})}),
         call(*e, one, {})});
    e->roots = {first_root, second_root};
    trace_model(e, {false, true});
    const expression before = *e;
    const cut first_cut{.expression = e.get(), .root = first_root, .frontier = {first_x}};
    const cut second_cut{.expression = e.get(), .root = second_root, .frontier = {second_x}};
    EXPECT_CALL(make_cut, make_cut(_)).WillOnce(Return(first_cut)).WillOnce(Return(second_cut));

    EXPECT_FALSE(sut.try_create_helper(*e));
    EXPECT_FALSE(sut.try_create_helper(*e));
    EXPECT_EQ(*e, before);
    EXPECT_TRUE(reach.get_helpers().empty());
    EXPECT_EQ(index.get_cuts(2), entries_of_both(second_cut, first_cut));
    expect_trace_is_fresh();
    expect_reach_is_fresh();
}

TEST_F(HelperCreatorIntegrationTest, AnOverlappingCutIsNeverPaired) {
    // model(x) = (((x ^ 1) ^ 1) ^ 1) ^ 1: the inner (x ^ 1) ^ 1, down to x, is kept first; the whole tree, down to x,
    // does the same but holds it, so both stay in the index and nothing is extracted.
    const expression_t e = make_expression(1);
    const node_id x = param(*e, 0);
    const node_id inner = call(*e, exclusive_or, {call(*e, exclusive_or, {x, call(*e, one, {})}), call(*e, one, {})});
    const node_id root =
        call(*e, exclusive_or, {call(*e, exclusive_or, {inner, call(*e, one, {})}), call(*e, one, {})});
    e->roots = {root};
    trace_model(e, {false});
    const expression before = *e;
    const cut inner_cut{.expression = e.get(), .root = inner, .frontier = {x}};
    const cut whole_cut{.expression = e.get(), .root = root, .frontier = {x}};
    EXPECT_CALL(make_cut, make_cut(_)).WillOnce(Return(inner_cut)).WillOnce(Return(whole_cut));

    EXPECT_FALSE(sut.try_create_helper(*e));
    EXPECT_FALSE(sut.try_create_helper(*e));
    EXPECT_EQ(*e, before);
    EXPECT_TRUE(reach.get_helpers().empty());
    EXPECT_EQ(index.get_cuts(2), entries_of_both(whole_cut, inner_cut));
    expect_trace_is_fresh();
    expect_reach_is_fresh();
}

TEST_F(HelperCreatorIntegrationTest, ACutKeptInTheIndexThatLeftTheModelIsDroppedAndNotPaired) {
    // Three equal trees, (x ^ 1) ^ 1, one at each root. The first is kept in the index, then shared with the second,
    // which erases the first's root. A cut at that old root, put back in the index, is dropped when the third equal
    // tree looks it up, so the third finds no partner and is kept in its place.
    const expression_t e = make_expression(1);
    const node_id first_x = param(*e, 0);
    const node_id first_root =
        call(*e, exclusive_or, {call(*e, exclusive_or, {first_x, call(*e, one, {})}), call(*e, one, {})});
    const node_id second_x = param(*e, 0);
    const node_id second_root =
        call(*e, exclusive_or, {call(*e, exclusive_or, {second_x, call(*e, one, {})}), call(*e, one, {})});
    const node_id third_x = param(*e, 0);
    const node_id third_root =
        call(*e, exclusive_or, {call(*e, exclusive_or, {third_x, call(*e, one, {})}), call(*e, one, {})});
    e->roots = {first_root, second_root, third_root};
    trace_model(e, {false, false, false});
    const cut stale{.expression = e.get(), .root = first_root, .frontier = {first_x}};
    const cut third_cut{.expression = e.get(), .root = third_root, .frontier = {third_x}};
    EXPECT_CALL(make_cut, make_cut(_))
        .WillOnce(Return(stale))
        .WillOnce(Return(cut{.expression = e.get(), .root = second_root, .frontier = {second_x}}));
    ASSERT_FALSE(sut.try_create_helper(*e));
    ASSERT_TRUE(sut.try_create_helper(*e));
    ASSERT_FALSE(reach.has_node(first_root));
    // Keep a cut whose root the sharing erased, as if drawn before it.
    index.set_cuts(2, entries_of(stale));
    const expression before = *e;
    EXPECT_CALL(make_cut, make_cut(_)).WillOnce(Return(third_cut));

    EXPECT_FALSE(sut.try_create_helper(*e));
    EXPECT_EQ(*e, before);
    EXPECT_EQ(index.get_cuts(2), entries_of(third_cut));
    expect_trace_is_fresh();
    expect_reach_is_fresh();
}

TEST_F(HelperCreatorIntegrationTest, ACutTakingItsInputsInAnotherOrderSharesOneHelperWiredTheOtherWay) {
    // model(x, y) gives !(!x && y) twice: first as !(and(not x, y)), over x then y, and then as !(and(y, not x)), over
    // y then x. The first is kept in the index wired both ways. In order it disagrees with the second (on x != y);
    // swapped, handing its first input the second's x and its second the second's y, it agrees on every row. So it is
    // extracted into helper(a, b) = !(!a && b), and a call of it over the second's x then y takes the second's place.
    samples = {sample{.inputs = {false, false}, .outputs = {true, true}},
               sample{.inputs = {true, false}, .outputs = {true, true}},
               sample{.inputs = {false, true}, .outputs = {false, false}},
               sample{.inputs = {true, true}, .outputs = {true, true}}};
    const expression_t e = make_expression(2);
    const node_id first_x = param(*e, 0);
    const node_id first_y = param(*e, 1);
    const node_id first_root = call(*e, negate, {call(*e, both, {call(*e, negate, {first_x}), first_y})});
    const node_id second_y = param(*e, 1);
    const node_id second_x = param(*e, 0);
    const node_id second_root = call(*e, negate, {call(*e, both, {second_y, call(*e, negate, {second_x})})});
    e->roots = {first_root, second_root};
    trace_model_on_samples(e);
    const cut first_cut{.expression = e.get(), .root = first_root, .frontier = {first_x, first_y}};
    const cut second_cut{.expression = e.get(), .root = second_root, .frontier = {second_y, second_x}};
    EXPECT_CALL(make_cut, make_cut(_)).WillOnce(Return(first_cut)).WillOnce(Return(second_cut));
    EXPECT_CALL(draw, draw(_)).Times(0);

    EXPECT_FALSE(sut.try_create_helper(*e));
    EXPECT_EQ(index.get_cuts(2), entries_of(first_cut));
    EXPECT_TRUE(sut.try_create_helper(*e));
    ASSERT_EQ(e->roots.size(), 2u);
    const node::call& first_call = std::get<node::call>(e->nodes.at(e->roots.front()).content);
    const node::call& second_call = std::get<node::call>(e->nodes.at(e->roots.back()).content);
    const definition_t helper = first_call.definition;
    EXPECT_EQ(second_call.definition, helper);
    ASSERT_NE(helper->expression, nullptr);
    EXPECT_EQ(helper->expression->nodes.size(), 5u);
    EXPECT_EQ(first_call.children, (std::vector<node_id>{first_x, first_y}));
    EXPECT_EQ(second_call.children, (std::vector<node_id>{second_x, second_y}));
    EXPECT_EQ(e->nodes.size(), 6u);
    EXPECT_EQ(reach.get_callers(helper->expression.get()), 2u);
    EXPECT_EQ(reach.get_helpers(), (std::vector<definition_t>{helper}));
    EXPECT_EQ(count_evaluations(helper->expression), 2u);
    EXPECT_TRUE(index.get_cuts(2).empty());
    expect_trace_is_fresh();
    expect_reach_is_fresh();
}
