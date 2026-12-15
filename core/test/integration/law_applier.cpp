#include <cstddef>
#include <limits>
#include <memory>
#include <utility>
#include <variant>
#include <vector>
#include <gmock/gmock.h>
#include <gtest/gtest.h>
#include "infrastructure/call_inliner.hpp"
#include "infrastructure/candidate_fitter.hpp"
#include "infrastructure/candidate_writer.hpp"
#include "infrastructure/cut_reader.hpp"
#include "infrastructure/cut_replacer.hpp"
#include "infrastructure/cycle_detector.hpp"
#include "infrastructure/definition_maker.hpp"
#include "infrastructure/evaluation_finder.hpp"
#include "infrastructure/example_fitter.hpp"
#include "infrastructure/expression_finder.hpp"
#include "infrastructure/gain_finder.hpp"
#include "infrastructure/id_maker.hpp"
#include "infrastructure/law_applier.hpp"
#include "infrastructure/law_matcher.hpp"
#include "infrastructure/model_tracer.hpp"
#include "infrastructure/move_acceptor.hpp"
#include "infrastructure/name_maker.hpp"
#include "infrastructure/node_replacer.hpp"
#include "infrastructure/primitive_maker.hpp"
#include "infrastructure/record_inliner.hpp"
#include "infrastructure/record_replacer.hpp"
#include "infrastructure/region_finder.hpp"
#include "infrastructure/row_reader.hpp"
#include "infrastructure/sample_fitter.hpp"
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

using definition_t = std::shared_ptr<const function_definition>;
using expression_t = std::shared_ptr<expression>;
using definition_maker_t = definition_maker<tracing_evaluator>;
using model_tracer_t = model_tracer<sample_fitter, trace, trace>;
using slack_finder_t = slack_finder<trace, step_counter>;
using row_reader_t = row_reader<step_counter>;
using cut_reader_t = cut_reader<region_finder, signature_finder, trace, evaluation_finder, row_reader_t>;
using candidate_fitter_t =
    candidate_fitter<cycle_detector, slack_finder_t, example_fitter, evaluation_finder, row_reader_t>;
using syntax_replacer_t = syntax_replacer<id_maker, node_replacer>;
using cut_replacer_t = cut_replacer<syntax_replacer_t, record_replacer>;
using syntax_inliner_t = syntax_inliner<id_maker, node_replacer>;
using call_inliner_t = call_inliner<syntax_inliner_t, trace, evaluation_finder, record_inliner>;
using gain_finder_t = gain_finder<expression_finder>;
using term_writer_t = term_writer<id_maker>;
using move_acceptor_t = move_acceptor<NiceMock<MockDraw>>;
using candidate_writer_t =
    candidate_writer<gain_finder_t, move_acceptor_t, candidate_fitter_t, cut_replacer_t, call_inliner_t>;
using law_matcher_t = law_matcher<subtree_reader>;
using law_applier_t = law_applier<expression_finder, law_matcher_t, cut_reader_t, term_writer_t, definition_maker_t,
                                  name_maker, candidate_writer_t, NiceMock<MockDraw>>;

// Applying a law of Boolean algebra to a traced model with every real component, the draws aside: `draw` picks the
// match (the first, unless a test says otherwise) and the acceptor, at infinite temperature, takes any change in
// size whatever `accept_draw` gives. The model takes two bits and is traced on all four rows. Declared in dependency order.
struct LawApplierIntegrationTest : public ::testing::Test {
    size_t step_budget = 60;

    NiceMock<MockDraw> draw;
    NiceMock<MockDraw> accept_draw;
    id_maker ids;
    name_maker names;
    node_replacer nodes;
    tracing_evaluator evaluator;
    definition_maker_t definitions{evaluator};
    primitive_maker primitives;
    sample_fitter sample_fitting;
    example_fitter example_fitting;
    trace kept;
    model_tracer_t tracer{sample_fitting, kept, kept};
    step_counter steps;
    slack_finder_t slacks{kept, steps};
    evaluation_finder evaluations;
    cycle_detector cycles;
    region_finder regions;
    signature_finder signatures;
    row_reader_t rows{steps};
    cut_reader_t reader{regions, signatures, kept, evaluations, rows};
    candidate_fitter_t candidate_fitting{cycles, slacks, example_fitting, evaluations, rows};
    syntax_replacer_t syntax_replacing{ids, nodes};
    record_replacer record_replacing;
    cut_replacer_t replacer{syntax_replacing, record_replacing};
    syntax_inliner_t syntax_inlining{ids, nodes};
    record_inliner record_inlining;
    call_inliner_t inliner{syntax_inlining, kept, evaluations, record_inlining};
    expression_finder expressions;
    gain_finder_t gains{expressions};
    term_writer_t term_writing{ids};
    move_acceptor_t acceptor{accept_draw, std::numeric_limits<double>::infinity()};
    candidate_writer_t writer{gains, acceptor, candidate_fitting, replacer, inliner};
    subtree_reader subtrees;
    law_matcher_t matcher{subtrees};
    law_applier_t sut{expressions, matcher, reader, term_writing, definitions, names, writer, draw};

    definition_t and_definition = primitives.make_primitive(
        "and", 2, [](record&, size_t&, const std::vector<bool>& arguments) { return arguments[0] && arguments[1]; });
    definition_t or_definition = primitives.make_primitive(
        "or", 2, [](record&, size_t&, const std::vector<bool>& arguments) { return arguments[0] || arguments[1]; });
    definition_t not_definition = primitives.make_primitive(
        "not", 1, [](record&, size_t&, const std::vector<bool>& arguments) { return !arguments[0]; });

    // not(not(x)) → x, and(x, x) → x, and x → not(not(x)).
    law double_negation{.pattern = apply(not_definition, {apply(not_definition, {variable(0)})}),
                        .rewrite = variable(0)};
    law idempotence{.pattern = apply(and_definition, {variable(0), variable(0)}), .rewrite = variable(0)};
    law double_negation_introduction{.pattern = variable(0),
                                     .rewrite = apply(not_definition, {apply(not_definition, {variable(0)})})};

    definition_t model;
    std::vector<sample> samples{sample{.inputs = {false, false}, .outputs = {}},
                                sample{.inputs = {false, true}, .outputs = {}},
                                sample{.inputs = {true, false}, .outputs = {}},
                                sample{.inputs = {true, true}, .outputs = {}}};

    void SetUp() override {
        ON_CALL(draw, draw(_)).WillByDefault(Return(0));
        ON_CALL(accept_draw, draw(_)).WillByDefault(Return(999999));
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
    }
    // The model's output on each row, as the kept trace holds it.
    std::vector<bool> kept_outputs() {
        std::vector<bool> outputs;
        for (const record& root : kept.get_records())
            outputs.push_back(root.output);
        return outputs;
    }
    const node& root_node(const expression_t& e) {
        return e->nodes.at(e->roots.at(0));
    }
    // The kept trace must be what tracing the model afresh on the same samples gives: record for record, the same
    // outputs, steps, evaluations (expression, arguments) and node IDs.
    void expect_trace_is_fresh() {
        trace fresh;
        model_tracer_t fresh_tracer{sample_fitting, fresh, fresh};
        ASSERT_TRUE(fresh_tracer.trace_model(*model, samples, kept.get_budget()));
        ASSERT_EQ(kept.get_records().size(), fresh.get_records().size());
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

TEST_F(LawApplierIntegrationTest, DoubleNegationIsRemovedAndTheTraceStaysFresh) {
    // model(x0, x1) = or(not(not(x0)), x1)
    const expression_t e = make_expression(2);
    const node_id x0 = param(*e, 0);
    const node_id x1 = param(*e, 1);
    e->roots = {call(*e, or_definition, {call(*e, not_definition, {call(*e, not_definition, {x0})}), x1})};
    trace_model(e, {false, true, true, true});
    ASSERT_EQ(e->nodes.size(), 5u);

    EXPECT_CALL(draw, draw(1)).WillOnce(Return(0));
    EXPECT_TRUE(sut.try_apply_law(*e, double_negation));

    EXPECT_EQ(e->nodes.size(), 3u);
    const node::call& root = std::get<node::call>(root_node(e).content);
    EXPECT_EQ(root.definition, or_definition);
    ASSERT_EQ(root.children.size(), 2u);
    EXPECT_EQ(std::get<node::param>(e->nodes.at(root.children[0]).content).index, 0u);
    EXPECT_EQ(std::get<node::param>(e->nodes.at(root.children[1]).content).index, 1u);
    EXPECT_EQ(kept_outputs(), (std::vector<bool>{false, true, true, true}));
    expect_trace_is_fresh();
}

TEST_F(LawApplierIntegrationTest, ALawThatMatchesNowhereChangesNothing) {
    // model(x0, x1) = or(x0, x1)
    const expression_t e = make_expression(2);
    e->roots = {call(*e, or_definition, {param(*e, 0), param(*e, 1)})};
    trace_model(e, {false, true, true, true});
    const expression before = *e;

    EXPECT_FALSE(sut.try_apply_law(*e, double_negation));

    EXPECT_EQ(*e, before);
    expect_trace_is_fresh();
}

TEST_F(LawApplierIntegrationTest, IdempotenceOverTwoParamsThatDisagreeIsRefusedAndNothingChanges) {
    // model(x0, x1) = and(x0, x1): the pattern and(x, x) matches, but x0 and x1 differ on the data.
    const expression_t e = make_expression(2);
    e->roots = {call(*e, and_definition, {param(*e, 0), param(*e, 1)})};
    trace_model(e, {false, false, false, true});
    const expression before = *e;

    EXPECT_FALSE(sut.try_apply_law(*e, idempotence));

    EXPECT_EQ(*e, before);
    EXPECT_EQ(kept_outputs(), (std::vector<bool>{false, false, false, true}));
    expect_trace_is_fresh();
}

TEST_F(LawApplierIntegrationTest, IdempotenceOverTwoReadsOfOneParamIsWritten) {
    // model(x0, x1) = or(and(x0, x0), x1): both reads of x0 agree, so the and goes.
    const expression_t e = make_expression(2);
    e->roots = {call(*e, or_definition, {call(*e, and_definition, {param(*e, 0), param(*e, 0)}), param(*e, 1)})};
    trace_model(e, {false, true, true, true});

    EXPECT_TRUE(sut.try_apply_law(*e, idempotence));

    EXPECT_EQ(e->nodes.size(), 3u);
    const node::call& root = std::get<node::call>(root_node(e).content);
    EXPECT_EQ(root.definition, or_definition);
    EXPECT_EQ(std::get<node::param>(e->nodes.at(root.children[0]).content).index, 0u);
    EXPECT_EQ(kept_outputs(), (std::vector<bool>{false, true, true, true}));
    expect_trace_is_fresh();
}

TEST_F(LawApplierIntegrationTest, ARootVariableLawGrowsTheWholeModel) {
    // model(x0, x1) = or(x0, x1), its root numbered last: the law matches at all three nodes, and the root is drawn.
    const expression_t e = make_expression(2);
    e->roots = {call(*e, or_definition, {param(*e, 0), param(*e, 1)})};
    trace_model(e, {false, true, true, true});

    EXPECT_CALL(draw, draw(3)).WillOnce(Return(2));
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
    EXPECT_EQ(kept_outputs(), (std::vector<bool>{false, true, true, true}));
    expect_trace_is_fresh();
}

TEST_F(LawApplierIntegrationTest, ARootVariableLawGrowsAParam) {
    // model(x0, x1) = or(x0, x1); the first match, x1's param (numbered second), is drawn.
    const expression_t e = make_expression(2);
    const node_id x0 = param(*e, 0);
    const node_id x1 = param(*e, 1);
    e->roots = {call(*e, or_definition, {x0, x1})};
    trace_model(e, {false, true, true, true});

    EXPECT_CALL(draw, draw(3)).WillOnce(Return(1));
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
    EXPECT_EQ(kept_outputs(), (std::vector<bool>{false, true, true, true}));
    expect_trace_is_fresh();
}

TEST_F(LawApplierIntegrationTest, GrowingThenRemovingDoubleNegationRestoresTheModelsShape) {
    const expression_t e = make_expression(2);
    e->roots = {call(*e, and_definition, {param(*e, 0), param(*e, 1)})};
    trace_model(e, {false, false, false, true});

    EXPECT_CALL(draw, draw(3)).WillOnce(Return(2));
    ASSERT_TRUE(sut.try_apply_law(*e, double_negation_introduction));
    ASSERT_EQ(e->nodes.size(), 5u);
    EXPECT_CALL(draw, draw(1)).WillOnce(Return(0));
    EXPECT_TRUE(sut.try_apply_law(*e, double_negation));

    EXPECT_EQ(e->nodes.size(), 3u);
    EXPECT_EQ(std::get<node::call>(root_node(e).content).definition, and_definition);
    EXPECT_EQ(kept_outputs(), (std::vector<bool>{false, false, false, true}));
    expect_trace_is_fresh();
}
