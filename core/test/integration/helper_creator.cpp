#include <cstddef>
#include <memory>
#include <optional>
#include <set>
#include <utility>
#include <variant>
#include <vector>
#include <gmock/gmock.h>
#include <gtest/gtest.h>
#include "infrastructure/candidate_fitter.hpp"
#include "infrastructure/cut_copier.hpp"
#include "infrastructure/cut_extractor.hpp"
#include "infrastructure/cut_reader.hpp"
#include "infrastructure/cut_replacer.hpp"
#include "infrastructure/cycle_detector.hpp"
#include "infrastructure/definition_maker.hpp"
#include "infrastructure/evaluation_finder.hpp"
#include "infrastructure/example_fitter.hpp"
#include "infrastructure/helper_creator.hpp"
#include "infrastructure/id_maker.hpp"
#include "infrastructure/model_indexer.hpp"
#include "infrastructure/model_tracer.hpp"
#include "infrastructure/name_maker.hpp"
#include "infrastructure/neighbourhood_warmer.hpp"
#include "infrastructure/node_indexer.hpp"
#include "infrastructure/node_replacer.hpp"
#include "infrastructure/node_unindexer.hpp"
#include "infrastructure/primitive_maker.hpp"
#include "infrastructure/reach_store.hpp"
#include "infrastructure/record_extractor.hpp"
#include "infrastructure/record_replacer.hpp"
#include "infrastructure/region_finder.hpp"
#include "infrastructure/row_reader.hpp"
#include "infrastructure/sample_fitter.hpp"
#include "infrastructure/signature_finder.hpp"
#include "infrastructure/slack_finder.hpp"
#include "infrastructure/step_counter.hpp"
#include "infrastructure/syntax_extractor.hpp"
#include "infrastructure/syntax_replacer.hpp"
#include "infrastructure/trace.hpp"
#include "infrastructure/tracing_evaluator.hpp"

namespace {

using ::testing::_;
using ::testing::NiceMock;
using ::testing::Return;

// Drawing cuts at random is outside the slice: each test says which cuts are made, in order.
struct MockMakeCut {
    MOCK_METHOD(std::optional<cut>, make_cut, (expression&));
};

using definition_t = std::shared_ptr<const function_definition>;
using expression_t = std::shared_ptr<expression>;
using definition_maker_t = definition_maker<tracing_evaluator>;
using model_tracer_t = model_tracer<sample_fitter, trace, trace>;
using slack_finder_t = slack_finder<trace, trace, step_counter>;
using row_reader_t = row_reader<step_counter>;
using cut_reader_t = cut_reader<region_finder, signature_finder, trace, evaluation_finder, row_reader_t>;
using candidate_fitter_t =
    candidate_fitter<cycle_detector, slack_finder_t, example_fitter, evaluation_finder, row_reader_t>;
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
using helper_creator_t = helper_creator<NiceMock<MockMakeCut>, cut_reader_t, region_finder, signature_finder,
                                        cut_copier_t, candidate_fitter_t, cut_extractor_t, cut_replacer_t, name_maker>;

// Creating a helper two places share with every real component but the cut maker: copying and fitting a partner,
// extracting it and replacing the first cut by a call to it. Declared in dependency order.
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
    sample_fitter sample_fitting;
    example_fitter example_fitting;
    trace kept;
    model_tracer_t tracer{sample_fitting, kept, kept};
    step_counter steps;
    slack_finder_t slacks{kept, kept, steps};
    evaluation_finder evaluations;
    cycle_detector cycles;
    region_finder regions;
    signature_finder signatures;
    row_reader_t rows{steps};
    cut_reader_t reader{regions, signatures, kept, evaluations, rows};
    candidate_fitter_t candidate_fitting{cycles, slacks, example_fitting, evaluations, rows};
    syntax_replacer_t syntax_replacing{ids, nodes, node_indexing, node_unindexing, warming};
    record_replacer record_replacing;
    cut_replacer_t replacer{syntax_replacing, record_replacing, steps, kept, kept};
    cut_copier_t cut_copying{ids, definitions};
    syntax_extractor_t syntax_extracting{cut_copying, syntax_replacing};
    record_extractor_t record_extracting{record_replacing};
    cut_extractor_t extractor{regions, signatures, kept, evaluations, rows, slacks, syntax_extracting,
                              record_extracting, kept, kept};
    NiceMock<MockMakeCut> make_cut;
    name_maker names;
    helper_creator_t sut{make_cut,          reader,    regions,  signatures, cut_copying,
                         candidate_fitting, extractor, replacer, names,      4};

    definition_t one = primitives.make_primitive(
        "one", 0, [](record&, size_t&, const std::vector<bool>&) { return true; });
    definition_t zero = primitives.make_primitive(
        "zero", 0, [](record&, size_t&, const std::vector<bool>&) { return false; });
    definition_t exclusive_or = primitives.make_primitive(
        "xor", 2, [](record&, size_t&, const std::vector<bool>& arguments) { return arguments[0] != arguments[1]; });
    definition_t first = primitives.make_primitive(
        "first", 2, [](record&, size_t&, const std::vector<bool>& arguments) { return arguments[0]; });
    // No function is a value, so a function is chosen by a bit: apply(s, x) calls `on_true` on x if s holds and
    // `on_false` otherwise, and apply_twice(s, x) does it twice. Each test sets the two.
    definition_t on_true;
    definition_t on_false;
    definition_t apply = primitives.make_primitive(
        "apply", 2, [this](record& owner, size_t& remaining_steps, const std::vector<bool>& arguments) {
            return apply_function(arguments[0], owner, remaining_steps, arguments[1]);
        });
    definition_t apply_twice = primitives.make_primitive(
        "apply_twice", 2, [this](record& owner, size_t& remaining_steps, const std::vector<bool>& arguments) {
            const bool once = apply_function(arguments[0], owner, remaining_steps, arguments[1]);
            return apply_function(arguments[0], owner, remaining_steps, once);
        });

    definition_t model;
    std::vector<sample> samples{sample{.inputs = {true}, .outputs = {}},
                                sample{.inputs = {false}, .outputs = {}},
                                sample{.inputs = {true}, .outputs = {}}};

    bool apply_function(bool selector, record& owner, size_t& remaining_steps, bool value) {
        const definition_t& applied = selector ? on_true : on_false;
        return applied->callable(owner, remaining_steps, {value});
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
    // outputs, steps, evaluations (expression, arguments) and node IDs; and each root's kept step total must be a
    // fresh count of it.
    void expect_trace_is_fresh() {
        trace fresh;
        model_tracer_t fresh_tracer{sample_fitting, fresh, fresh};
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
            EXPECT_EQ(kept_record->output, fresh_record->output);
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
                    pending.emplace_back(&kept_node->second, &fresh_node);
                    ++kept_node;
                }
            }
        }
    }
};

}

TEST_F(HelperCreatorIntegrationTest, TwoEqualSubtreesBecomeTwoCallsOfOneHelper) {
    // model(x) gives two bits, (x ^ 1) ^ 1 twice. The first tree, down to its x, is the first cut; the second, down to
    // its x, the partner: helper(a, b) = (a ^ 1) ^ 1 takes both places.
    const expression_t e = make_expression(1);
    const node_id first_x = param(*e, 0);
    const node_id first_root =
        call(*e, exclusive_or, {call(*e, exclusive_or, {first_x, call(*e, one, {})}), call(*e, one, {})});
    const node_id second_x = param(*e, 0);
    const node_id second_root =
        call(*e, exclusive_or, {call(*e, exclusive_or, {second_x, call(*e, one, {})}), call(*e, one, {})});
    e->roots = {first_root, second_root};
    trace_model(e, {false, false});
    EXPECT_CALL(make_cut, make_cut(_))
        .WillOnce(Return(cut{.expression = e.get(), .root = first_root, .frontier = {first_x}}))
        .WillOnce(Return(cut{.expression = e.get(), .root = second_root, .frontier = {second_x}}));

    EXPECT_TRUE(sut.try_create_helper(*e));
    // helper(x, x') at each root, over its own x.
    ASSERT_EQ(e->roots.size(), 2u);
    const node::call& first_call = std::get<node::call>(e->nodes.at(e->roots.front()).content);
    const node::call& second_call = std::get<node::call>(e->nodes.at(e->roots.back()).content);
    EXPECT_EQ(first_call.definition, second_call.definition);
    const definition_t helper = first_call.definition;
    ASSERT_NE(helper->expression, nullptr);
    EXPECT_EQ(first_call.children.front(), first_x);
    EXPECT_EQ(second_call.children.front(), second_x);
    EXPECT_EQ(e->nodes.size(), 6u);
    EXPECT_EQ(helper->expression->nodes.size(), 5u);
    EXPECT_EQ(reach.get_callers(helper->expression.get()), 2u);
    EXPECT_EQ(reach.get_helpers(), (std::vector<definition_t>{helper}));
    EXPECT_EQ(count_evaluations(helper->expression), 6u);
    expect_trace_is_fresh();
    expect_reach_is_fresh();
}

TEST_F(HelperCreatorIntegrationTest, APartnerThatDisagreesWithTheFirstCutChangesNothing) {
    // model(x) gives two bits, (x ^ 1) ^ 1 and x ^ 1: the second tree, down to its x, flips x once where the first
    // flips it twice, so its copy is refused and nothing is extracted.
    const expression_t e = make_expression(1);
    const node_id first_x = param(*e, 0);
    const node_id first_root =
        call(*e, exclusive_or, {call(*e, exclusive_or, {first_x, call(*e, one, {})}), call(*e, one, {})});
    const node_id second_x = param(*e, 0);
    const node_id second_root = call(*e, exclusive_or, {second_x, call(*e, one, {})});
    e->roots = {first_root, second_root};
    trace_model(e, {false, true});
    const expression before = *e;
    EXPECT_CALL(make_cut, make_cut(_))
        .WillOnce(Return(cut{.expression = e.get(), .root = first_root, .frontier = {first_x}}))
        .WillRepeatedly(Return(cut{.expression = e.get(), .root = second_root, .frontier = {second_x}}));

    EXPECT_FALSE(sut.try_create_helper(*e));
    EXPECT_EQ(*e, before);
    EXPECT_TRUE(reach.get_helpers().empty());
    expect_trace_is_fresh();
    expect_reach_is_fresh();
}

TEST_F(HelperCreatorIntegrationTest, AnOverlappingPartnerIsNeverExtracted) {
    // model(x) = (x ^ 1) ^ 1: the partner is the inner xor, inside the first cut.
    const expression_t e = make_expression(1);
    const node_id x = param(*e, 0);
    const node_id inner = call(*e, exclusive_or, {x, call(*e, one, {})});
    const node_id root = call(*e, exclusive_or, {inner, call(*e, one, {})});
    e->roots = {root};
    trace_model(e, {false});
    const expression before = *e;
    EXPECT_CALL(make_cut, make_cut(_))
        .WillOnce(Return(cut{.expression = e.get(), .root = root, .frontier = {x}}))
        .WillRepeatedly(Return(cut{.expression = e.get(), .root = inner, .frontier = {x}}));

    EXPECT_FALSE(sut.try_create_helper(*e));
    EXPECT_EQ(*e, before);
    expect_trace_is_fresh();
    expect_reach_is_fresh();
}
