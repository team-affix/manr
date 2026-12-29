#include <cstddef>
#include <memory>
#include <optional>
#include <set>
#include <utility>
#include <vector>
#include <gtest/gtest.h>
#include "infrastructure/bit_reader.hpp"
#include "infrastructure/definition_maker.hpp"
#include "infrastructure/id_maker.hpp"
#include "infrastructure/id_store.hpp"
#include "infrastructure/model_tracer.hpp"
#include "infrastructure/primitive_maker.hpp"
#include "infrastructure/sample_fitter.hpp"
#include "infrastructure/sample_transposer.hpp"
#include "infrastructure/slack_finder.hpp"
#include "infrastructure/step_counter.hpp"
#include "infrastructure/trace.hpp"
#include "infrastructure/tracing_evaluator.hpp"
#include "value_objects/evaluation_failure.hpp"

namespace {

using id_maker_t = id_maker<id_store, id_store>;
using definition_t = std::shared_ptr<const function_definition>;
using expression_t = std::shared_ptr<expression>;
using bits_t = std::vector<bool>;
using definition_maker_t = definition_maker<tracing_evaluator>;
using model_tracer_t = model_tracer<sample_transposer, sample_fitter, trace, trace>;
using slack_finder_t = slack_finder<trace, trace, step_counter>;

// Evaluating expressions with real definitions, primitives and the step charger, and tracing a model with the real
// transposer, fitter and trace. Declared in dependency order.
struct TracingEvaluatorIntegrationTest : public ::testing::Test {
    size_t step_budget = 60;

    id_store next_id;
    id_maker_t ids{next_id, next_id};
    tracing_evaluator sut;
    definition_maker_t definitions{sut};
    primitive_maker primitives;
    bit_reader bit_reading;
    sample_transposer transposer;
    sample_fitter sample_fitting;
    trace kept;
    model_tracer_t tracer{transposer, sample_fitting, kept, kept};
    step_counter steps;
    slack_finder_t slacks{kept, kept, steps};

    definition_t falsity = primitives.make_primitive(
        "false", 0, [](record&, size_t&, const columns& arguments) {
            return bit_column::fill(arguments.row_count, false);
        });
    definition_t conjunction = primitives.make_primitive("and", 2, [this](record&, size_t&, const columns& arguments) {
        bits_t outputs(arguments.row_count);
        for (size_t row = 0; row < arguments.row_count; ++row)
            outputs[row] = bit_reading.read_bit(arguments.bits[0], row) && bit_reading.read_bit(arguments.bits[1], row);
        return bit_column::pack(outputs);
    });
    definition_t disjunction = primitives.make_primitive("or", 2, [this](record&, size_t&, const columns& arguments) {
        bits_t outputs(arguments.row_count);
        for (size_t row = 0; row < arguments.row_count; ++row)
            outputs[row] = bit_reading.read_bit(arguments.bits[0], row) || bit_reading.read_bit(arguments.bits[1], row);
        return bit_column::pack(outputs);
    });
    definition_t negation = primitives.make_primitive("not", 1, [this](record&, size_t&, const columns& arguments) {
        bits_t outputs(arguments.row_count);
        for (size_t row = 0; row < arguments.row_count; ++row)
            outputs[row] = !bit_reading.read_bit(arguments.bits[0], row);
        return bit_column::pack(outputs);
    });

    definition_t model;
    std::vector<sample> samples{sample{.inputs = {false, false}, .outputs = {}},
                                sample{.inputs = {true, false}, .outputs = {}},
                                sample{.inputs = {true, true}, .outputs = {}}};

    // The columns of `bits`, each as long as the first.
    static columns make_columns(std::vector<bits_t> bits) {
        const size_t row_count = bits.empty() ? 0 : bits.front().size();
        columns made{.row_count = row_count, .bits = {}};
        for (const bits_t& column : bits)
            made.bits.push_back(bit_column::pack(column));
        return made;
    }
    expression_t make_expression(size_t parameter_count) {
        return std::make_shared<expression>(expression{.parameter_count = parameter_count, .roots = {}, .nodes = {}});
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
    // flip(x) = or(not(x), false): three steps.
    definition_t make_flip() {
        const expression_t flip_expression = make_expression(1);
        flip_expression->roots = {call(*flip_expression, disjunction,
                                       {call(*flip_expression, negation, {param(*flip_expression, 0)}),
                                        call(*flip_expression, falsity, {})})};
        return definitions.make_definition("flip", flip_expression);
    }
    // twice(x) = flip(flip(x)): two steps and the flips' six.
    definition_t make_twice(const definition_t& flip) {
        const expression_t twice_expression = make_expression(1);
        twice_expression->roots = {call(*twice_expression, flip,
                                        {call(*twice_expression, flip, {param(*twice_expression, 0)})})};
        return definitions.make_definition("twice", twice_expression);
    }
    // Makes the model and traces it on the samples, each giving the outputs at its place.
    void trace_model(const expression_t& e, const std::vector<bits_t>& outputs) {
        model = definitions.make_definition("model", e);
        for (size_t index = 0; index < samples.size(); ++index)
            samples[index].outputs = outputs[index];
        ASSERT_TRUE(tracer.trace_model(*model, samples, step_budget));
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
        struct compared_t {
            const record* kept;
            const record* fresh;
        };
        std::vector<compared_t> pending;
        for (size_t index = 0; index < fresh.get_records().size(); ++index)
            pending.push_back(compared_t{&kept.get_records()[index], &fresh.get_records()[index]});
        while (!pending.empty()) {
            const compared_t compared = pending.back();
            pending.pop_back();
            EXPECT_EQ(compared.kept->outputs, compared.fresh->outputs);
            EXPECT_EQ(compared.kept->steps, compared.fresh->steps);
            ASSERT_EQ(compared.kept->evaluations.size(), compared.fresh->evaluations.size());
            for (size_t index = 0; index < compared.fresh->evaluations.size(); ++index) {
                const evaluation& kept_evaluation = *compared.kept->evaluations[index];
                const evaluation& fresh_evaluation = *compared.fresh->evaluations[index];
                ASSERT_EQ(kept_evaluation.expression.get(), fresh_evaluation.expression.get());
                EXPECT_EQ(kept_evaluation.arguments, fresh_evaluation.arguments);
                EXPECT_EQ(kept_evaluation.owners, fresh_evaluation.owners);
                ASSERT_EQ(kept_evaluation.records.size(), fresh_evaluation.records.size());
                auto kept_record = kept_evaluation.records.begin();
                for (const auto& [id, fresh_record] : fresh_evaluation.records) {
                    ASSERT_EQ(kept_record->first, id);
                    EXPECT_EQ(kept_record->second.outputs.row_count, kept_evaluation.arguments.row_count);
                    pending.push_back(compared_t{&kept_record->second, &fresh_record});
                    ++kept_record;
                }
            }
        }
    }
};

}

TEST_F(TracingEvaluatorIntegrationTest, LogicOverParamsAndCallsGivesARecordForEveryNodeWithABitForEveryRow) {
    // and(or(x0, false), x1) on four rows that differ.
    const expression_t e = make_expression(2);
    const node_id x0 = param(*e, 0);
    const node_id either = call(*e, disjunction, {x0, call(*e, falsity, {})});
    const node_id both = call(*e, conjunction, {either, param(*e, 1)});
    e->roots = {both};
    size_t remaining_steps = 100;
    const columns arguments = make_columns({{false, true, false, true}, {false, false, true, true}});
    const std::unique_ptr<evaluation> made = sut.evaluate(e, arguments, remaining_steps);

    EXPECT_EQ(made->expression, e);
    EXPECT_EQ(made->arguments, arguments);
    EXPECT_EQ(made->records.at(x0).outputs, bit_column::pack({false, true, false, true}));
    EXPECT_EQ(made->records.at(either).outputs, bit_column::pack({false, true, false, true}));
    EXPECT_EQ(made->records.at(both).outputs, bit_column::pack({false, false, false, true}));
    EXPECT_EQ(made->records.size(), e->nodes.size());
    // Steps are per row: the same three calls run on every row at once.
    EXPECT_EQ(made->records.at(both).steps, 1u);
    EXPECT_EQ(remaining_steps, 97u);
}

TEST_F(TracingEvaluatorIntegrationTest, OneRowIsEvaluatedLikeMany) {
    const expression_t e = make_expression(2);
    const node_id either = call(*e, disjunction, {param(*e, 0), call(*e, falsity, {})});
    const node_id both = call(*e, conjunction, {either, param(*e, 1)});
    e->roots = {both};
    size_t remaining_steps = 100;
    const std::unique_ptr<evaluation> made = sut.evaluate(e, make_columns({{true}, {false}}), remaining_steps);

    EXPECT_EQ(made->records.at(either).outputs, bit_column::pack({true}));
    EXPECT_EQ(made->records.at(both).outputs, bit_column::pack({false}));
    EXPECT_EQ(remaining_steps, 97u);
}

TEST_F(TracingEvaluatorIntegrationTest, EveryRootOfAnExpressionIsEvaluated) {
    // y0 = and(x0, x1), y1 = not(x0)
    const expression_t e = make_expression(2);
    const node_id both = call(*e, conjunction, {param(*e, 0), param(*e, 1)});
    const node_id negated = call(*e, negation, {param(*e, 0)});
    e->roots = {both, negated};
    size_t remaining_steps = 100;
    const std::unique_ptr<evaluation> made =
        sut.evaluate(e, make_columns({{false, true, true}, {true, false, true}}), remaining_steps);

    EXPECT_EQ(made->records.at(both).outputs, bit_column::pack({false, false, true}));
    EXPECT_EQ(made->records.at(negated).outputs, bit_column::pack({true, false, false}));
    EXPECT_EQ(made->records.size(), e->nodes.size());
    EXPECT_EQ(remaining_steps, 98u);
}

TEST_F(TracingEvaluatorIntegrationTest, ACallToAnExpressionMakesAnEvaluationOfEveryRowOwnedByTheCallsRecord) {
    // model(x) = or(flip(x), x)
    const definition_t flip = make_flip();
    const expression_t e = make_expression(1);
    const node_id flipped = call(*e, flip, {param(*e, 0)});
    e->roots = {call(*e, disjunction, {flipped, param(*e, 0)})};
    size_t remaining_steps = 100;
    const std::unique_ptr<evaluation> made = sut.evaluate(e, make_columns({{false, true}}), remaining_steps);

    EXPECT_EQ(made->records.at(e->roots.front()).outputs, bit_column::pack({true, true}));
    EXPECT_EQ(made->owners, (std::set<node_id>{flipped}));
    const record& call_record = made->records.at(flipped);
    EXPECT_EQ(call_record.outputs, bit_column::pack({true, false}));
    ASSERT_EQ(call_record.evaluations.size(), 1u);
    const evaluation& inner = *call_record.evaluations.front();
    EXPECT_EQ(inner.expression, flip->expression);
    EXPECT_EQ(inner.arguments, make_columns({{false, true}}));
    EXPECT_EQ(inner.records.at(flip->expression->roots.front()).outputs, bit_column::pack({true, false}));
    EXPECT_EQ(inner.records.size(), flip->expression->nodes.size());
}

TEST_F(TracingEvaluatorIntegrationTest, ACallsRecordIsChargedOnlyItsOwnStepAndCountsWhatItsEvaluationSpent) {
    const definition_t flip = make_flip();
    const expression_t e = make_expression(1);
    const node_id flipped = call(*e, flip, {param(*e, 0)});
    e->roots = {call(*e, disjunction, {flipped, param(*e, 0)})};
    size_t remaining_steps = 100;
    const std::unique_ptr<evaluation> made = sut.evaluate(e, make_columns({{false, true, true}}), remaining_steps);

    const record& call_record = made->records.at(flipped);
    EXPECT_EQ(call_record.steps, 1u);
    EXPECT_EQ(steps.count_steps(call_record), 4u);
    EXPECT_EQ(made->records.at(e->roots.front()).steps, 1u);
    EXPECT_EQ(remaining_steps, 95u);
}

TEST_F(TracingEvaluatorIntegrationTest, ACallInsideACalledExpressionOwnsItsEvaluationInTurn) {
    // model(x) = twice(x)
    const definition_t flip = make_flip();
    const definition_t twice = make_twice(flip);
    const expression_t e = make_expression(1);
    const node_id applied = call(*e, twice, {param(*e, 0)});
    e->roots = {applied};
    size_t remaining_steps = 100;
    const std::unique_ptr<evaluation> made = sut.evaluate(e, make_columns({{false, true}}), remaining_steps);

    const record& call_record = made->records.at(applied);
    EXPECT_EQ(call_record.outputs, bit_column::pack({false, true}));
    ASSERT_EQ(call_record.evaluations.size(), 1u);
    const evaluation& twice_evaluation = *call_record.evaluations.front();
    const expression& twice_expression = *twice->expression;
    const node_id outer = twice_expression.roots.front();
    const node_id inner = std::get<node::call>(twice_expression.nodes.at(outer).content).children.front();
    ASSERT_EQ(twice_evaluation.records.at(inner).evaluations.size(), 1u);
    ASSERT_EQ(twice_evaluation.records.at(outer).evaluations.size(), 1u);
    EXPECT_EQ(twice_evaluation.records.at(inner).evaluations.front()->arguments, make_columns({{false, true}}));
    EXPECT_EQ(twice_evaluation.records.at(outer).evaluations.front()->arguments, make_columns({{true, false}}));
    // twice's own step; the flips' steps are charged in twice's evaluation, their ors, nots and falses in theirs.
    EXPECT_EQ(call_record.steps, 1u);
    EXPECT_EQ(steps.count_steps(call_record), 9u);
    EXPECT_EQ(remaining_steps, 91u);
}

TEST_F(TracingEvaluatorIntegrationTest, AnExpressionKeepsTheDefinitionsItCallsAlive) {
    const expression_t e = make_expression(1);
    std::weak_ptr<const function_definition> watched;
    {
        const definition_t flip = make_flip();
        watched = flip;
        e->roots = {call(*e, flip, {param(*e, 0)})};
    }
    EXPECT_FALSE(watched.expired());
    size_t remaining_steps = 100;
    const std::unique_ptr<evaluation> made = sut.evaluate(e, make_columns({{true, false}}), remaining_steps);
    EXPECT_EQ(made->records.at(e->roots.front()).outputs, bit_column::pack({false, true}));
    EXPECT_EQ(made->records.at(e->roots.front()).evaluations.size(), 1u);
}

TEST_F(TracingEvaluatorIntegrationTest, AnEvaluationOutlivesTheDefinitionOfItsExpression) {
    std::unique_ptr<evaluation> made;
    std::weak_ptr<const expression> watched;
    {
        const definition_t flip = make_flip();
        watched = flip->expression;
        size_t remaining_steps = 100;
        record owner{.outputs = {}, .steps = 0, .evaluations = {}};
        EXPECT_EQ(flip->callable(owner, remaining_steps, make_columns({{false, true}})),
                  bit_column::pack({true, false}));
        made = std::move(owner.evaluations.front());
    }
    EXPECT_FALSE(watched.expired());
    EXPECT_EQ(made->records.at(made->expression->roots.front()).outputs, bit_column::pack({true, false}));
    made.reset();
    EXPECT_TRUE(watched.expired());
}

TEST_F(TracingEvaluatorIntegrationTest, RunningOutOfStepsAtAnyDepthThrowsAndSpendsEveryStep) {
    // model(x) = and(twice(x), x) spends 10 steps on every row at once.
    const definition_t twice = make_twice(make_flip());
    const expression_t e = make_expression(1);
    e->roots = {call(*e, conjunction, {call(*e, twice, {param(*e, 0)}), param(*e, 0)})};
    const columns arguments = make_columns({{true, false, true}});
    for (size_t budget = 0; budget < 10; ++budget) {
        size_t remaining_steps = budget;
        try {
            sut.evaluate(e, arguments, remaining_steps);
            ADD_FAILURE() << "budget " << budget;
        } catch (const evaluation_failure& failure) {
            EXPECT_EQ(failure.reason, evaluation_failure::reason_t::step_budget_exhausted);
        }
        EXPECT_EQ(remaining_steps, 0u);
    }
    size_t remaining_steps = 10;
    const std::unique_ptr<evaluation> made = sut.evaluate(e, arguments, remaining_steps);
    EXPECT_EQ(made->records.at(e->roots.front()).outputs, bit_column::pack({true, false, true}));
    EXPECT_EQ(remaining_steps, 0u);
}

TEST_F(TracingEvaluatorIntegrationTest, ADefinitionTakesAsManyBitsAsItsExpression) {
    const definition_t flip = make_flip();
    EXPECT_EQ(flip->parameter_count, 1u);
    const expression_t constant = make_expression(0);
    constant->roots = {call(*constant, falsity, {})};
    EXPECT_EQ(definitions.make_definition("constant", constant)->parameter_count, 0u);
    const expression_t ignoring = make_expression(3);
    ignoring->roots = {param(*ignoring, 1)};
    EXPECT_EQ(definitions.make_definition("ignoring", ignoring)->parameter_count, 3u);
}

TEST_F(TracingEvaluatorIntegrationTest, AnExpressionOfNoParamsGivesABitOnEveryRow) {
    // constant() = false, called on three rows of no argument.
    const expression_t constant = make_expression(0);
    constant->roots = {call(*constant, falsity, {})};
    size_t remaining_steps = 100;
    const std::unique_ptr<evaluation> made =
        sut.evaluate(constant, columns{.row_count = 3, .bits = {}}, remaining_steps);
    EXPECT_EQ(made->records.at(constant->roots.front()).outputs, bit_column::pack({false, false, false}));
    EXPECT_EQ(remaining_steps, 99u);
}

TEST_F(TracingEvaluatorIntegrationTest, TracingAModelKeepsOneRecordOfItsCallOnAllTheSamples) {
    // model(x0, x1) = twice(x0) spends 1 + 9 steps on each sample.
    const definition_t twice = make_twice(make_flip());
    const expression_t e = make_expression(2);
    e->roots = {call(*e, twice, {param(*e, 0)})};
    trace_model(e, {{false}, {true}, {true}});

    EXPECT_EQ(kept.get_budget(), step_budget);
    ASSERT_EQ(kept.get_records().size(), 1u);
    const record& root = kept.get_records().front();
    EXPECT_EQ(root.outputs, bit_column::pack({false, true, true}));
    EXPECT_EQ(root.steps, 1u);
    ASSERT_EQ(root.evaluations.size(), 1u);
    EXPECT_EQ(root.evaluations.front()->expression, e);
    EXPECT_EQ(root.evaluations.front()->arguments, make_columns({{false, true, true}, {false, false, true}}));
    EXPECT_EQ(steps.count_steps(root), 10u);
    EXPECT_EQ(kept.get_steps(root), 10u);
    EXPECT_EQ(slacks.find_slack(root), step_budget - 10);
    expect_trace_is_fresh();
}

TEST_F(TracingEvaluatorIntegrationTest, TracingAModelOfSeveralOutputsKeepsEveryRootsColumn) {
    // y0 = and(x0, x1), y1 = not(x0)
    const expression_t e = make_expression(2);
    const node_id both = call(*e, conjunction, {param(*e, 0), param(*e, 1)});
    const node_id negated = call(*e, negation, {param(*e, 0)});
    e->roots = {both, negated};
    trace_model(e, {{false, true}, {false, false}, {true, false}});

    ASSERT_EQ(kept.get_records().size(), 1u);
    const record& root = kept.get_records().front();
    EXPECT_EQ(root.outputs, bit_column::pack({false, false, true}));
    ASSERT_EQ(root.evaluations.size(), 1u);
    EXPECT_EQ(root.evaluations.front()->records.at(both).outputs, bit_column::pack({false, false, true}));
    EXPECT_EQ(root.evaluations.front()->records.at(negated).outputs, bit_column::pack({true, false, false}));
    EXPECT_EQ(steps.count_steps(root), 3u);
    expect_trace_is_fresh();
}

TEST_F(TracingEvaluatorIntegrationTest, TracingAModelOnNoSamplesKeepsTheBudgetAndNoRecord) {
    const expression_t e = make_expression(2);
    e->roots = {call(*e, disjunction, {param(*e, 0), call(*e, falsity, {})})};
    samples.clear();
    trace_model(e, {});

    EXPECT_EQ(kept.get_budget(), step_budget);
    EXPECT_TRUE(kept.get_records().empty());
    expect_trace_is_fresh();
}

TEST_F(TracingEvaluatorIntegrationTest, AModelThatMissesASampleIsNotTraced) {
    const expression_t e = make_expression(2);
    e->roots = {call(*e, disjunction, {param(*e, 0), call(*e, falsity, {})})};
    model = definitions.make_definition("model", e);
    samples[0].outputs = {false};
    samples[1].outputs = {true};
    samples[2].outputs = {false};
    EXPECT_FALSE(tracer.trace_model(*model, samples, step_budget));
    EXPECT_TRUE(kept.get_records().empty());
    EXPECT_EQ(kept.get_budget(), 0u);
}

TEST_F(TracingEvaluatorIntegrationTest, AModelThatMissesALaterOutputIsNotTraced) {
    const expression_t e = make_expression(2);
    const node_id both = call(*e, conjunction, {param(*e, 0), param(*e, 1)});
    const node_id negated = call(*e, negation, {param(*e, 0)});
    e->roots = {both, negated};
    model = definitions.make_definition("model", e);
    samples[0].outputs = {false, true};
    samples[1].outputs = {false, true};
    samples[2].outputs = {true, false};
    EXPECT_FALSE(tracer.trace_model(*model, samples, step_budget));
    EXPECT_TRUE(kept.get_records().empty());
}

TEST_F(TracingEvaluatorIntegrationTest, AModelThatRunsOutOfStepsIsNotTracedAndAnEarlierTraceStays) {
    const expression_t e = make_expression(2);
    e->roots = {call(*e, disjunction, {param(*e, 0), call(*e, falsity, {})})};
    trace_model(e, {{false}, {true}, {true}});

    // Three steps a sample: a budget of two refuses, and the trace of 60 stays.
    EXPECT_FALSE(tracer.trace_model(*model, samples, 2));
    EXPECT_EQ(kept.get_budget(), step_budget);
    ASSERT_EQ(kept.get_records().size(), 1u);
    EXPECT_EQ(slacks.find_slack(kept.get_records().front()), step_budget - 3);
    EXPECT_TRUE(tracer.trace_model(*model, samples, 3));
    EXPECT_EQ(slacks.find_slack(kept.get_records().front()), 0u);
    expect_trace_is_fresh();
}
