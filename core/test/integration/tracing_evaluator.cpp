#include <any>
#include <cstddef>
#include <memory>
#include <optional>
#include <typeindex>
#include <utility>
#include <variant>
#include <vector>
#include <gtest/gtest.h>
#include "infrastructure/definition_maker.hpp"
#include "infrastructure/equality_table.hpp"
#include "infrastructure/example_fitter.hpp"
#include "infrastructure/function_applier.hpp"
#include "infrastructure/id_maker.hpp"
#include "infrastructure/model_tracer.hpp"
#include "infrastructure/primitive_maker.hpp"
#include "infrastructure/slack_finder.hpp"
#include "infrastructure/step_counter.hpp"
#include "infrastructure/trace.hpp"
#include "infrastructure/tracing_evaluator.hpp"
#include "infrastructure/type_finder.hpp"
#include "infrastructure/type_pool.hpp"
#include "infrastructure/value_comparer.hpp"
#include "value_objects/evaluation_failure.hpp"

namespace {

using definition_t = std::shared_ptr<const function_definition>;
using expression_t = std::shared_ptr<expression>;
using definition_maker_t = definition_maker<tracing_evaluator, type_finder, type_pool>;
using value_comparer_t = value_comparer<equality_table>;
using example_fitter_t = example_fitter<value_comparer_t>;
using model_tracer_t = model_tracer<example_fitter_t, trace, trace>;
using slack_finder_t = slack_finder<trace, step_counter>;

// Evaluating expressions with real definitions, primitives, function values and the step charger, and tracing a model
// with the real fitter and trace. Declared in dependency order.
struct TracingEvaluatorIntegrationTest : public ::testing::Test {
    size_t step_budget = 60;

    type_pool types;
    equality_table equalities;
    id_maker ids;
    type_finder node_types;
    tracing_evaluator sut;
    definition_maker_t definitions{sut, node_types, types};
    primitive_maker primitives;
    function_applier applier;
    value_comparer_t comparer{equalities};
    example_fitter_t example_fitting{comparer};
    trace kept;
    model_tracer_t tracer{example_fitting, kept, kept};
    step_counter steps;
    slack_finder_t slacks{kept, steps};

    const type* int_type = types.intern(type{.content = std::type_index(typeid(int))});
    const type* constant_type = function_type({}, int_type);
    const type* unary_type = function_type({int_type}, int_type);
    const type* binary_type = function_type({int_type, int_type}, int_type);
    const type* applying_type = function_type({unary_type, int_type}, int_type);

    definition_t one = primitives.make_primitive(
        "one", constant_type, [](record&, size_t&, const std::any*) { return std::any(1); });
    definition_t two = primitives.make_primitive(
        "two", constant_type, [](record&, size_t&, const std::any*) { return std::any(2); });
    definition_t add = primitives.make_primitive("add", binary_type, [](record&, size_t&, const std::any* arguments) {
        return std::any(std::any_cast<int>(arguments[0]) + std::any_cast<int>(arguments[1]));
    });
    definition_t multiply = primitives.make_primitive(
        "multiply", binary_type, [](record&, size_t&, const std::any* arguments) {
            return std::any(std::any_cast<int>(arguments[0]) * std::any_cast<int>(arguments[1]));
        });
    definition_t first = primitives.make_primitive(
        "first", binary_type, [](record&, size_t&, const std::any* arguments) { return arguments[0]; });
    // apply(f, x) = f(x) and apply_twice(f, x) = f(f(x)): higher-order primitives.
    definition_t apply = primitives.make_primitive(
        "apply", applying_type, [this](record& owner, size_t& remaining_steps, const std::any* arguments) {
            return applier.apply_function(std::any_cast<function_value>(arguments[0]), owner, remaining_steps,
                                          {arguments[1]});
        });
    definition_t apply_twice = primitives.make_primitive(
        "apply_twice", applying_type, [this](record& owner, size_t& remaining_steps, const std::any* arguments) {
            const function_value applied = std::any_cast<function_value>(arguments[0]);
            const std::any once = applier.apply_function(applied, owner, remaining_steps, {arguments[1]});
            return applier.apply_function(applied, owner, remaining_steps, {once});
        });

    definition_t model;
    std::vector<example> examples{example{.inputs = {std::any(1)}, .output = {}},
                                  example{.inputs = {std::any(5)}, .output = {}},
                                  example{.inputs = {std::any(-3)}, .output = {}}};

    void SetUp() override {
        equalities.insert(typeid(int), type_equality{.equals = [](const std::any& left, const std::any& right) {
                              return std::any_cast<int>(left) == std::any_cast<int>(right);
                          }});
    }

    const type* function_type(std::vector<const type*> parameter_types, const type* return_type) {
        return types.intern(type{.content = function_signature{.parameter_types = std::move(parameter_types),
                                                               .return_type = return_type}});
    }
    expression_t make_expression(std::vector<const type*> parameter_types) {
        return std::make_shared<expression>(
            expression{.parameter_types = std::move(parameter_types), .root = 0, .nodes = {}});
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
    node_id reference(expression& e, definition_t definition) {
        const node_id id = ids.make_id();
        e.nodes.emplace(id, node{.content = node::reference{.definition = std::move(definition)}});
        return id;
    }
    // Makes the model, with outputs x + `offset`, and traces it on the examples.
    void trace_model(const expression_t& e, int offset) {
        model = definitions.make_definition("model", e);
        for (example& seen : examples)
            seen.output = std::any_cast<int>(seen.inputs[0]) + offset;
        ASSERT_TRUE(tracer.trace_model(*model, examples, step_budget));
    }
    size_t slack_sum() {
        size_t sum = 0;
        for (const record& root : kept.get_records())
            sum += slacks.find_slack(root);
        return sum;
    }
    // The kept trace must be what tracing the model afresh on the same examples gives: record for record, the same
    // outputs, steps, evaluations (expression, arguments) and node IDs.
    void expect_trace_is_fresh() {
        trace fresh;
        model_tracer_t fresh_tracer{example_fitting, fresh, fresh};
        ASSERT_TRUE(fresh_tracer.trace_model(*model, examples, kept.get_budget()));
        ASSERT_EQ(kept.get_records().size(), fresh.get_records().size());
        const auto same_value = [this](const type* compared, const std::any& left, const std::any& right) {
            if (std::holds_alternative<std::type_index>(compared->content))
                return comparer.compare_values(compared, left, right);
            const function_value& left_function = std::any_cast<const function_value&>(left);
            const function_value& right_function = std::any_cast<const function_value&>(right);
            return left_function.definition == right_function.definition &&
                   left_function.captured.size() == right_function.captured.size();
        };
        struct compared_t {
            const record* kept;
            const record* fresh;
            const type* output_type;
        };
        std::vector<compared_t> pending;
        const type* const return_type = std::get<function_signature>(model->function_type->content).return_type;
        for (size_t index = 0; index < fresh.get_records().size(); ++index)
            pending.push_back(compared_t{&kept.get_records()[index], &fresh.get_records()[index], return_type});
        while (!pending.empty()) {
            const compared_t compared = pending.back();
            pending.pop_back();
            EXPECT_TRUE(same_value(compared.output_type, compared.kept->output, compared.fresh->output));
            EXPECT_EQ(compared.kept->steps, compared.fresh->steps);
            ASSERT_EQ(compared.kept->evaluations.size(), compared.fresh->evaluations.size());
            for (size_t index = 0; index < compared.fresh->evaluations.size(); ++index) {
                const evaluation& kept_evaluation = *compared.kept->evaluations[index];
                const evaluation& fresh_evaluation = *compared.fresh->evaluations[index];
                const expression& e = *fresh_evaluation.expression;
                ASSERT_EQ(kept_evaluation.expression.get(), &e);
                ASSERT_EQ(kept_evaluation.arguments.size(), fresh_evaluation.arguments.size());
                for (size_t argument = 0; argument < fresh_evaluation.arguments.size(); ++argument)
                    EXPECT_TRUE(same_value(e.parameter_types.at(argument), kept_evaluation.arguments[argument],
                                           fresh_evaluation.arguments[argument]));
                ASSERT_EQ(kept_evaluation.records.size(), fresh_evaluation.records.size());
                auto kept_record = kept_evaluation.records.begin();
                for (const auto& [id, fresh_record] : fresh_evaluation.records) {
                    ASSERT_EQ(kept_record->first, id);
                    pending.push_back(compared_t{&kept_record->second, &fresh_record, node_types.find_type(e, id)});
                    ++kept_record;
                }
            }
        }
    }
};

}

TEST_F(TracingEvaluatorIntegrationTest, ArithmeticOverParamsAndCallsGivesARecordForEveryNode) {
    // (x + 1) * y
    const expression_t e = make_expression({int_type, int_type});
    const node_id sum = call(*e, add, {param(*e, 0), call(*e, one, {})});
    const node_id product = call(*e, multiply, {sum, param(*e, 1)});
    e->root = product;
    size_t remaining_steps = 100;
    const std::unique_ptr<evaluation> made = sut.evaluate(e, {std::any(4), std::any(6)}, remaining_steps);

    EXPECT_EQ(made->expression, e);
    EXPECT_EQ(std::any_cast<int>(made->records.at(sum).output), 5);
    EXPECT_EQ(std::any_cast<int>(made->records.at(product).output), 30);
    EXPECT_EQ(made->records.size(), e->nodes.size());
    EXPECT_EQ(made->records.at(product).steps, 1u);
    EXPECT_EQ(remaining_steps, 97u);
}

TEST_F(TracingEvaluatorIntegrationTest, ACallToAnExpressionMakesAnEvaluationOwnedByTheCallsRecord) {
    // model(x) = increment(x) * x
    const expression_t increment_expression = make_expression({int_type});
    increment_expression->root =
        call(*increment_expression, add, {param(*increment_expression, 0), call(*increment_expression, one, {})});
    const definition_t increment = definitions.make_definition("increment", increment_expression);
    const expression_t e = make_expression({int_type});
    const node_id incremented = call(*e, increment, {param(*e, 0)});
    e->root = call(*e, multiply, {incremented, param(*e, 0)});
    size_t remaining_steps = 100;
    const std::unique_ptr<evaluation> made = sut.evaluate(e, {std::any(4)}, remaining_steps);

    EXPECT_EQ(std::any_cast<int>(made->records.at(e->root).output), 20);
    const record& call_record = made->records.at(incremented);
    ASSERT_EQ(call_record.evaluations.size(), 1u);
    const evaluation& inner = *call_record.evaluations.front();
    EXPECT_EQ(inner.expression, increment_expression);
    ASSERT_EQ(inner.arguments.size(), 1u);
    EXPECT_EQ(std::any_cast<int>(inner.arguments.front()), 4);
    EXPECT_EQ(std::any_cast<int>(inner.records.at(increment_expression->root).output), 5);
    EXPECT_EQ(inner.records.size(), increment_expression->nodes.size());
}

TEST_F(TracingEvaluatorIntegrationTest, ACallsRecordIsChargedOnlyItsOwnStepAndCountsWhatItsEvaluationSpent) {
    const expression_t increment_expression = make_expression({int_type});
    increment_expression->root =
        call(*increment_expression, add, {param(*increment_expression, 0), call(*increment_expression, one, {})});
    const definition_t increment = definitions.make_definition("increment", increment_expression);
    const expression_t e = make_expression({int_type});
    const node_id incremented = call(*e, increment, {param(*e, 0)});
    e->root = call(*e, multiply, {incremented, param(*e, 0)});
    size_t remaining_steps = 100;
    const std::unique_ptr<evaluation> made = sut.evaluate(e, {std::any(4)}, remaining_steps);

    const record& call_record = made->records.at(incremented);
    EXPECT_EQ(call_record.steps, 1u);
    EXPECT_EQ(steps.count_steps(call_record), 3u);
    EXPECT_EQ(made->records.at(e->root).steps, 1u);
    EXPECT_EQ(remaining_steps, 96u);
}

TEST_F(TracingEvaluatorIntegrationTest, AHigherOrderPrimitiveOwnsTheEvaluationsOfTheFunctionItApplies) {
    // model(x) = apply_twice(increment, x)
    const expression_t increment_expression = make_expression({int_type});
    increment_expression->root =
        call(*increment_expression, add, {param(*increment_expression, 0), call(*increment_expression, one, {})});
    const definition_t increment = definitions.make_definition("increment", increment_expression);
    const expression_t e = make_expression({int_type});
    const node_id named = reference(*e, increment);
    const node_id applied = call(*e, apply_twice, {named, param(*e, 0)});
    e->root = applied;
    size_t remaining_steps = 100;
    const std::unique_ptr<evaluation> made = sut.evaluate(e, {std::any(4)}, remaining_steps);

    const function_value& named_output = std::any_cast<const function_value&>(made->records.at(named).output);
    EXPECT_EQ(named_output.definition, increment);
    EXPECT_TRUE(named_output.captured.empty());
    EXPECT_EQ(made->records.at(named).steps, 0u);
    const record& call_record = made->records.at(applied);
    EXPECT_EQ(std::any_cast<int>(call_record.output), 6);
    ASSERT_EQ(call_record.evaluations.size(), 2u);
    EXPECT_EQ(std::any_cast<int>(call_record.evaluations[0]->arguments.at(0)), 4);
    EXPECT_EQ(std::any_cast<int>(call_record.evaluations[1]->arguments.at(0)), 5);
    // apply_twice's own step and the two calls of increment it made; their adds and ones are their evaluations'.
    EXPECT_EQ(call_record.steps, 3u);
    EXPECT_EQ(steps.count_steps(call_record), 7u);
    EXPECT_EQ(remaining_steps, 93u);
}

TEST_F(TracingEvaluatorIntegrationTest, AFunctionValueAppliesItsCapturedArgumentsFirst) {
    // first captured with 3, applied to 8.
    const function_value captured{.definition = first, .captured = {std::any(3)}};
    record owner{.output = {}, .steps = 0, .evaluations = {}};
    size_t remaining_steps = 10;
    EXPECT_EQ(std::any_cast<int>(applier.apply_function(captured, owner, remaining_steps, {std::any(8)})), 3);
    EXPECT_EQ(owner.steps, 1u);
    EXPECT_EQ(remaining_steps, 9u);
}

TEST_F(TracingEvaluatorIntegrationTest, AFunctionValueKeepsItsDefinitionAlive) {
    const expression_t e = make_expression({});
    std::weak_ptr<const function_definition> watched;
    {
        const expression_t increment_expression = make_expression({int_type});
        increment_expression->root =
            call(*increment_expression, add, {param(*increment_expression, 0), call(*increment_expression, one, {})});
        const definition_t increment = definitions.make_definition("increment", increment_expression);
        watched = increment;
        e->root = reference(*e, increment);
    }
    size_t remaining_steps = 100;
    std::unique_ptr<evaluation> made = sut.evaluate(e, {}, remaining_steps);
    const function_value output = std::any_cast<function_value>(made->records.at(e->root).output);
    made.reset();
    e->nodes.clear();
    EXPECT_FALSE(watched.expired());
    record owner{.output = {}, .steps = 0, .evaluations = {}};
    EXPECT_EQ(std::any_cast<int>(applier.apply_function(output, owner, remaining_steps, {std::any(8)})), 9);
    EXPECT_EQ(owner.evaluations.size(), 1u);
}

TEST_F(TracingEvaluatorIntegrationTest, AnEvaluationOutlivesTheDefinitionOfItsExpression) {
    std::unique_ptr<evaluation> made;
    std::weak_ptr<const expression> watched;
    {
        const expression_t increment_expression = make_expression({int_type});
        increment_expression->root =
            call(*increment_expression, add, {param(*increment_expression, 0), call(*increment_expression, one, {})});
        watched = increment_expression;
        const definition_t increment = definitions.make_definition("increment", increment_expression);
        size_t remaining_steps = 100;
        record owner{.output = {}, .steps = 0, .evaluations = {}};
        const std::any argument = 4;
        EXPECT_EQ(std::any_cast<int>(increment->callable(owner, remaining_steps, &argument)), 5);
        made = std::move(owner.evaluations.front());
    }
    EXPECT_FALSE(watched.expired());
    EXPECT_EQ(std::any_cast<int>(made->records.at(made->expression->root).output), 5);
    made.reset();
    EXPECT_TRUE(watched.expired());
}

TEST_F(TracingEvaluatorIntegrationTest, RunningOutOfStepsAtAnyDepthThrowsAndSpendsEveryStep) {
    // model(x) = apply_twice(increment, x) * x spends 8 steps.
    const expression_t increment_expression = make_expression({int_type});
    increment_expression->root =
        call(*increment_expression, add, {param(*increment_expression, 0), call(*increment_expression, one, {})});
    const definition_t increment = definitions.make_definition("increment", increment_expression);
    const expression_t e = make_expression({int_type});
    const node_id applied = call(*e, apply_twice, {reference(*e, increment), param(*e, 0)});
    e->root = call(*e, multiply, {applied, param(*e, 0)});
    for (size_t budget = 0; budget < 8; ++budget) {
        size_t remaining_steps = budget;
        try {
            sut.evaluate(e, {std::any(4)}, remaining_steps);
            ADD_FAILURE() << "budget " << budget;
        } catch (const evaluation_failure& failure) {
            EXPECT_EQ(failure.reason, evaluation_failure::reason_t::step_budget_exhausted);
        }
        EXPECT_EQ(remaining_steps, 0u);
    }
    size_t remaining_steps = 8;
    const std::unique_ptr<evaluation> made = sut.evaluate(e, {std::any(4)}, remaining_steps);
    EXPECT_EQ(std::any_cast<int>(made->records.at(e->root).output), 24);
    EXPECT_EQ(remaining_steps, 0u);
}

TEST_F(TracingEvaluatorIntegrationTest, AnExpressionsTypeIsReadOffItsSyntax) {
    const expression_t increment_expression = make_expression({int_type});
    increment_expression->root =
        call(*increment_expression, add, {param(*increment_expression, 0), call(*increment_expression, one, {})});
    const definition_t increment = definitions.make_definition("increment", increment_expression);
    EXPECT_EQ(increment->function_type, unary_type);
    EXPECT_EQ(increment->expression, increment_expression);
    const expression_t returns_function = make_expression({int_type});
    returns_function->root = reference(*returns_function, increment);
    EXPECT_EQ(definitions.make_definition("returns_function", returns_function)->function_type,
              function_type({int_type}, unary_type));
    const expression_t identity = make_expression({unary_type});
    identity->root = param(*identity, 0);
    EXPECT_EQ(definitions.make_definition("identity", identity)->function_type,
              function_type({unary_type}, unary_type));
}

TEST_F(TracingEvaluatorIntegrationTest, TracingAModelKeepsTheRecordOfItsCallOnEveryExample) {
    // model(x) = apply_twice(increment, x) spends 1 + 7 steps on each example.
    const expression_t increment_expression = make_expression({int_type});
    increment_expression->root =
        call(*increment_expression, add, {param(*increment_expression, 0), call(*increment_expression, one, {})});
    const definition_t increment = definitions.make_definition("increment", increment_expression);
    const expression_t e = make_expression({int_type});
    e->root = call(*e, apply_twice, {reference(*e, increment), param(*e, 0)});
    trace_model(e, 2);

    EXPECT_EQ(kept.get_budget(), step_budget);
    ASSERT_EQ(kept.get_records().size(), 3u);
    for (size_t index = 0; index < examples.size(); ++index) {
        const record& root = kept.get_records()[index];
        EXPECT_EQ(std::any_cast<int>(root.output), std::any_cast<int>(examples[index].output));
        EXPECT_EQ(root.steps, 1u);
        ASSERT_EQ(root.evaluations.size(), 1u);
        EXPECT_EQ(root.evaluations.front()->expression, e);
        EXPECT_EQ(steps.count_steps(root), 8u);
        EXPECT_EQ(slacks.find_slack(root), step_budget - 8);
    }
    expect_trace_is_fresh();
}

TEST_F(TracingEvaluatorIntegrationTest, AModelThatMissesAnExampleIsNotTraced) {
    const expression_t e = make_expression({int_type});
    e->root = call(*e, add, {param(*e, 0), call(*e, one, {})});
    model = definitions.make_definition("model", e);
    for (example& seen : examples)
        seen.output = std::any_cast<int>(seen.inputs[0]) + 1;
    examples.back().output = std::any(0);
    EXPECT_FALSE(tracer.trace_model(*model, examples, step_budget));
    EXPECT_TRUE(kept.get_records().empty());
    EXPECT_EQ(kept.get_budget(), 0u);
}

TEST_F(TracingEvaluatorIntegrationTest, AModelThatRunsOutOfStepsOnAnExampleIsNotTracedAndAnEarlierTraceStays) {
    const expression_t e = make_expression({int_type});
    e->root = call(*e, add, {param(*e, 0), call(*e, one, {})});
    trace_model(e, 1);

    // Three steps an example: a budget of two refuses, and the trace of 60 stays.
    EXPECT_FALSE(tracer.trace_model(*model, examples, 2));
    EXPECT_EQ(kept.get_budget(), step_budget);
    EXPECT_EQ(kept.get_records().size(), 3u);
    EXPECT_TRUE(tracer.trace_model(*model, examples, 3));
    EXPECT_EQ(slacks.find_slack(kept.get_records().front()), 0u);
    expect_trace_is_fresh();
}
