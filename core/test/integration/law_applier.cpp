#include <cstddef>
#include <memory>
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
#include "infrastructure/cut_reader.hpp"
#include "infrastructure/cut_replacer.hpp"
#include "infrastructure/cycle_detector.hpp"
#include "infrastructure/definition_maker.hpp"
#include "infrastructure/evaluation_finder.hpp"
#include "infrastructure/gain_finder.hpp"
#include "infrastructure/id_maker.hpp"
#include "infrastructure/id_store.hpp"
#include "infrastructure/law_applier.hpp"
#include "infrastructure/law_matcher.hpp"
#include "infrastructure/model_indexer.hpp"
#include "infrastructure/model_tracer.hpp"
#include "infrastructure/neighbourhood_warmer.hpp"
#include "infrastructure/name_maker.hpp"
#include "infrastructure/node_indexer.hpp"
#include "infrastructure/node_replacer.hpp"
#include "infrastructure/node_unindexer.hpp"
#include "infrastructure/primitive_maker.hpp"
#include "infrastructure/reach_store.hpp"
#include "infrastructure/record_inliner.hpp"
#include "infrastructure/record_replacer.hpp"
#include "infrastructure/region_finder.hpp"
#include "infrastructure/row_reader.hpp"
#include "infrastructure/sample_fitter.hpp"
#include "infrastructure/sample_transposer.hpp"
#include "infrastructure/signature_finder.hpp"
#include "infrastructure/slack_finder.hpp"
#include "infrastructure/step_counter.hpp"
#include "infrastructure/subtree_reader.hpp"
#include "infrastructure/syntax_inliner.hpp"
#include "infrastructure/syntax_replacer.hpp"
#include "infrastructure/term_writer.hpp"
#include "infrastructure/trace.hpp"
#include "infrastructure/tracing_evaluator.hpp"

namespace {

using ::testing::_;
using ::testing::NiceMock;
using ::testing::Return;

struct MockDraw {
    MOCK_METHOD(size_t, draw, (size_t));
};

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
using syntax_inliner_t = syntax_inliner<id_maker_t, node_replacer_t, node_indexer_t, node_unindexer_t,
                                        neighbourhood_warmer_t>;
using call_inliner_t = call_inliner<syntax_inliner_t, trace, evaluation_finder, record_inliner, step_counter,
                                    trace, trace>;
using gain_finder_t = gain_finder<reach_store>;
using term_writer_t = term_writer<id_maker_t>;
using candidate_writer_t = candidate_writer<candidate_fitter_t, cut_replacer_t, call_inliner_t>;
using law_matcher_t = law_matcher<subtree_reader>;
using law_applier_t = law_applier<reach_store, reach_store, law_matcher_t, cut_reader_t, term_writer_t,
                                  definition_maker_t, name_maker, gain_finder_t, candidate_writer_t,
                                  NiceMock<MockDraw>>;

// Applying a law of Boolean algebra to a traced model with every real component, the draws aside: `draw` picks the
// node the law is tried at, out of every node the store lists (the first listed, unless a test says otherwise; the
// store lists the traced model's nodes in the order of their IDs, and a write moves them). Whatever a rewrite does to
// the size, it is written if it agrees with the cut. The model takes two bits and is traced on all four rows. Declared
// in dependency order.
struct LawApplierIntegrationTest : public ::testing::Test {
    size_t step_budget = 60;

    NiceMock<MockDraw> draw;
    id_store next_id;
    id_maker_t ids{next_id, next_id};
    name_maker names;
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
    gain_finder_t gains{reach};
    term_writer_t term_writing{ids};
    candidate_writer_t writer{candidate_fitting, replacer, inliner};
    subtree_reader subtrees;
    law_matcher_t matcher{subtrees};
    law_applier_t sut{reach, reach, matcher, reader, term_writing, definitions, names, gains, writer, draw};

    definition_t and_definition =
        primitives.make_primitive("and", 2, [this](record&, size_t&, const columns& arguments) {
            bits_t outputs(arguments.row_count);
            for (size_t row = 0; row < arguments.row_count; ++row)
                outputs[row] = bit_reading.read_bit(arguments.bits[0], row)
                               && bit_reading.read_bit(arguments.bits[1], row);
            return bit_column::pack(outputs);
        });
    definition_t or_definition =
        primitives.make_primitive("or", 2, [this](record&, size_t&, const columns& arguments) {
            bits_t outputs(arguments.row_count);
            for (size_t row = 0; row < arguments.row_count; ++row)
                outputs[row] = bit_reading.read_bit(arguments.bits[0], row)
                               || bit_reading.read_bit(arguments.bits[1], row);
            return bit_column::pack(outputs);
        });
    definition_t not_definition =
        primitives.make_primitive("not", 1, [this](record&, size_t&, const columns& arguments) {
            bits_t outputs(arguments.row_count);
            for (size_t row = 0; row < arguments.row_count; ++row)
                outputs[row] = !bit_reading.read_bit(arguments.bits[0], row);
            return bit_column::pack(outputs);
        });

    // not(not(x)) → x, and(x, x) → x, and x → not(not(x)).
    law double_negation{.pattern = apply(not_definition, {apply(not_definition, {variable(0)})}),
                        .rewrite = variable(0)};
    law idempotence{.pattern = apply(and_definition, {variable(0), variable(0)}), .rewrite = variable(0)};
    law double_negation_introduction{.pattern = variable(0),
                                     .rewrite = apply(not_definition, {apply(not_definition, {variable(0)})})};
    // not(x) → not(and(x, x)): it reads x twice, so it can be inlined only where x is a param.
    law idempotence_introduction{.pattern = apply(not_definition, {variable(0)}),
                                 .rewrite = apply(not_definition, {apply(and_definition, {variable(0), variable(0)})})};

    definition_t model;
    std::vector<sample> samples{sample{.inputs = {false, false}, .outputs = {}},
                                sample{.inputs = {false, true}, .outputs = {}},
                                sample{.inputs = {true, false}, .outputs = {}},
                                sample{.inputs = {true, true}, .outputs = {}}};

    void SetUp() override {
        ON_CALL(draw, draw(_)).WillByDefault(Return(0));
    }
    static term variable(size_t index) {
        return term{.content = term::param{.index = index}};
    }
    static term apply(definition_t definition, std::vector<term> children) {
        return term{.content = term::call{.definition = std::move(definition), .children = std::move(children)}};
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
    // Makes the model and traces it on the four rows, which must give `outputs` in order.
    void trace_model(const expression_t& e, std::vector<bool> outputs) {
        model = definitions.make_definition("model", e);
        for (size_t index = 0; index < samples.size(); ++index)
            samples[index].outputs = {outputs[index]};
        ASSERT_TRUE(tracer.trace_model(*model, samples, step_budget));
        if (reach.get_callers(e.get()) == 0) model_indexing.index_model(*e);
    }
    // The model's output on each row, as the kept trace holds it: the column of its one record for all the rows.
    bit_column kept_outputs() {
        if (kept.get_records().size() != 1) {
            ADD_FAILURE() << kept.get_records().size() << " trace records";
            return {};
        }
        return kept.get_records().front().outputs;
    }
    // Where the store lists a node of the model, for `draw` to give.
    size_t find_index(const expression_t& e, node_id id) {
        for (size_t index = 0; index < reach.get_node_count(); ++index)
            if (reach.get_node(index) == std::pair<expression*, node_id>{e.get(), id}) return index;
        ADD_FAILURE() << "node " << id << " is not listed";
        return 0;
    }
    const node& root_node(const expression_t& e) {
        return e->nodes.at(e->roots.at(0));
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

TEST_F(LawApplierIntegrationTest, DoubleNegationIsRemovedAndTheTraceStaysFresh) {
    // model(x0, x1) = or(not(not(x0)), x1)
    const expression_t e = make_expression(2);
    const node_id x0 = param(*e, 0);
    const node_id x1 = param(*e, 1);
    const node_id negated = call(*e, not_definition, {call(*e, not_definition, {x0})});
    e->roots = {call(*e, or_definition, {negated, x1})};
    trace_model(e, {false, true, true, true});
    ASSERT_EQ(e->nodes.size(), 5u);

    // x1 is drawn first, where the law does not match, then the outer not.
    EXPECT_CALL(draw, draw(5)).WillOnce(Return(find_index(e, x1))).WillOnce(Return(find_index(e, negated)));
    EXPECT_TRUE(sut.try_apply_law(*e, double_negation));

    EXPECT_EQ(e->nodes.size(), 3u);
    const node::call& root = std::get<node::call>(root_node(e).content);
    EXPECT_EQ(root.definition, or_definition);
    ASSERT_EQ(root.children.size(), 2u);
    EXPECT_EQ(std::get<node::param>(e->nodes.at(root.children[0]).content).index, 0u);
    EXPECT_EQ(std::get<node::param>(e->nodes.at(root.children[1]).content).index, 1u);
    EXPECT_EQ(kept_outputs(), bit_column::pack({false, true, true, true}));
    expect_trace_is_fresh();
    expect_reach_is_fresh();
}

TEST_F(LawApplierIntegrationTest, ALawThatMatchesNowhereChangesNothing) {
    // model(x0, x1) = or(x0, x1)
    const expression_t e = make_expression(2);
    e->roots = {call(*e, or_definition, {param(*e, 0), param(*e, 1)})};
    trace_model(e, {false, true, true, true});
    const expression before = *e;

    EXPECT_CALL(draw, draw(3)).Times(k_core_default_max_law_tries).WillRepeatedly(Return(2));
    EXPECT_FALSE(sut.try_apply_law(*e, double_negation));

    EXPECT_EQ(*e, before);
    expect_trace_is_fresh();
    expect_reach_is_fresh();
}

TEST_F(LawApplierIntegrationTest, IdempotenceOverTwoParamsThatDisagreeIsRefusedAndNothingChanges) {
    // model(x0, x1) = and(x0, x1): the pattern and(x, x) matches, but x0 and x1 differ on the data.
    const expression_t e = make_expression(2);
    const node_id conjunction = call(*e, and_definition, {param(*e, 0), param(*e, 1)});
    e->roots = {conjunction};
    trace_model(e, {false, false, false, true});
    const expression before = *e;

    EXPECT_CALL(draw, draw(3)).WillOnce(Return(find_index(e, conjunction)));
    EXPECT_FALSE(sut.try_apply_law(*e, idempotence));

    EXPECT_EQ(*e, before);
    EXPECT_EQ(kept_outputs(), bit_column::pack({false, false, false, true}));
    expect_trace_is_fresh();
    expect_reach_is_fresh();
}

TEST_F(LawApplierIntegrationTest, IdempotenceOverTwoReadsOfOneParamIsWritten) {
    // model(x0, x1) = or(and(x0, x0), x1): both reads of x0 agree, so the and goes.
    const expression_t e = make_expression(2);
    const node_id conjunction = call(*e, and_definition, {param(*e, 0), param(*e, 0)});
    e->roots = {call(*e, or_definition, {conjunction, param(*e, 1)})};
    trace_model(e, {false, true, true, true});

    EXPECT_CALL(draw, draw(5)).WillOnce(Return(find_index(e, conjunction)));
    EXPECT_TRUE(sut.try_apply_law(*e, idempotence));

    EXPECT_EQ(e->nodes.size(), 3u);
    const node::call& root = std::get<node::call>(root_node(e).content);
    EXPECT_EQ(root.definition, or_definition);
    EXPECT_EQ(std::get<node::param>(e->nodes.at(root.children[0]).content).index, 0u);
    EXPECT_EQ(kept_outputs(), bit_column::pack({false, true, true, true}));
    expect_trace_is_fresh();
    expect_reach_is_fresh();
}

TEST_F(LawApplierIntegrationTest, ARootVariableLawGrowsTheWholeModel) {
    // model(x0, x1) = or(x0, x1): the law matches at all three nodes, and the root is drawn.
    const expression_t e = make_expression(2);
    e->roots = {call(*e, or_definition, {param(*e, 0), param(*e, 1)})};
    trace_model(e, {false, true, true, true});

    EXPECT_CALL(draw, draw(3)).WillOnce(Return(find_index(e, e->roots.front())));
    EXPECT_TRUE(sut.try_apply_law(*e, double_negation_introduction));

    EXPECT_EQ(e->nodes.size(), 5u);
    const node::call& outer = std::get<node::call>(root_node(e).content);
    EXPECT_EQ(outer.definition, not_definition);
    const node::call& inner = std::get<node::call>(e->nodes.at(outer.children.at(0)).content);
    EXPECT_EQ(inner.definition, not_definition);
    const node::call& kept_or = std::get<node::call>(e->nodes.at(inner.children.at(0)).content);
    EXPECT_EQ(kept_or.definition, or_definition);
    EXPECT_EQ(std::get<node::param>(e->nodes.at(kept_or.children.at(0)).content).index, 0u);
    EXPECT_EQ(std::get<node::param>(e->nodes.at(kept_or.children.at(1)).content).index, 1u);
    EXPECT_EQ(kept_outputs(), bit_column::pack({false, true, true, true}));
    expect_trace_is_fresh();
    expect_reach_is_fresh();
}

TEST_F(LawApplierIntegrationTest, ARootVariableLawGrowsAParam) {
    // model(x0, x1) = or(x0, x1); x1's param is drawn.
    const expression_t e = make_expression(2);
    const node_id x0 = param(*e, 0);
    const node_id x1 = param(*e, 1);
    e->roots = {call(*e, or_definition, {x0, x1})};
    trace_model(e, {false, true, true, true});

    EXPECT_CALL(draw, draw(3)).WillOnce(Return(find_index(e, x1)));
    EXPECT_TRUE(sut.try_apply_law(*e, double_negation_introduction));

    EXPECT_EQ(e->nodes.size(), 5u);
    const node::call& root = std::get<node::call>(root_node(e).content);
    EXPECT_EQ(root.definition, or_definition);
    EXPECT_EQ(root.children.at(0), x0);
    const node::call& outer = std::get<node::call>(e->nodes.at(root.children.at(1)).content);
    EXPECT_EQ(outer.definition, not_definition);
    const node::call& inner = std::get<node::call>(e->nodes.at(outer.children.at(0)).content);
    EXPECT_EQ(inner.definition, not_definition);
    EXPECT_EQ(std::get<node::param>(e->nodes.at(inner.children.at(0)).content).index, 1u);
    EXPECT_EQ(kept_outputs(), bit_column::pack({false, true, true, true}));
    expect_trace_is_fresh();
    expect_reach_is_fresh();
}

TEST_F(LawApplierIntegrationTest, GrowingThenRemovingDoubleNegationRestoresTheModelsShape) {
    const expression_t e = make_expression(2);
    e->roots = {call(*e, and_definition, {param(*e, 0), param(*e, 1)})};
    trace_model(e, {false, false, false, true});

    EXPECT_CALL(draw, draw(3)).WillOnce(Return(find_index(e, e->roots.front())));
    ASSERT_TRUE(sut.try_apply_law(*e, double_negation_introduction));
    ASSERT_EQ(e->nodes.size(), 5u);
    expect_reach_is_fresh();
    EXPECT_CALL(draw, draw(5)).WillOnce(Return(find_index(e, e->roots.front())));
    EXPECT_TRUE(sut.try_apply_law(*e, double_negation));

    EXPECT_EQ(e->nodes.size(), 3u);
    EXPECT_EQ(std::get<node::call>(root_node(e).content).definition, and_definition);
    EXPECT_EQ(kept_outputs(), bit_column::pack({false, false, false, true}));
    expect_trace_is_fresh();
    expect_reach_is_fresh();
}

TEST_F(LawApplierIntegrationTest, APlaceWhoseRewriteWouldComputeAnInputTwiceIsSkippedForOneThatReadsAParam) {
    // model(x0, x1) = or(not(not(x0)), x1). At the outer not, x is the inner not, a call read twice: no match. At the
    // inner not, x is x0.
    const expression_t e = make_expression(2);
    const node_id x0 = param(*e, 0);
    const node_id inner = call(*e, not_definition, {x0});
    const node_id outer = call(*e, not_definition, {inner});
    e->roots = {call(*e, or_definition, {outer, param(*e, 1)})};
    trace_model(e, {false, true, true, true});

    EXPECT_CALL(draw, draw(5)).WillOnce(Return(find_index(e, outer))).WillOnce(Return(find_index(e, inner)));
    EXPECT_TRUE(sut.try_apply_law(*e, idempotence_introduction));

    const node::call& root = std::get<node::call>(root_node(e).content);
    EXPECT_EQ(root.children.at(0), outer);
    const node::call& kept_outer = std::get<node::call>(e->nodes.at(outer).content);
    const node::call& written = std::get<node::call>(e->nodes.at(kept_outer.children.at(0)).content);
    EXPECT_EQ(written.definition, not_definition);
    const node::call& conjunction = std::get<node::call>(e->nodes.at(written.children.at(0)).content);
    EXPECT_EQ(conjunction.definition, and_definition);
    ASSERT_EQ(conjunction.children.size(), 2u);
    for (const node_id child : conjunction.children)
        EXPECT_EQ(std::get<node::param>(e->nodes.at(child).content).index, 0u);
    EXPECT_EQ(kept_outputs(), bit_column::pack({false, true, true, true}));
    expect_trace_is_fresh();
    expect_reach_is_fresh();
}

TEST_F(LawApplierIntegrationTest, WhenEveryPlaceDrawnWouldComputeAnInputTwiceNothingChanges) {
    const expression_t e = make_expression(2);
    const node_id outer = call(*e, not_definition, {call(*e, not_definition, {param(*e, 0)})});
    e->roots = {call(*e, or_definition, {outer, param(*e, 1)})};
    trace_model(e, {false, true, true, true});
    const expression before = *e;

    EXPECT_CALL(draw, draw(5)).Times(k_core_default_max_law_tries).WillRepeatedly(Return(find_index(e, outer)));
    EXPECT_FALSE(sut.try_apply_law(*e, idempotence_introduction));

    EXPECT_EQ(*e, before);
    expect_trace_is_fresh();
    expect_reach_is_fresh();
}
