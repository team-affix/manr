#include <any>
#include <memory>
#include <typeindex>
#include <utility>
#include <vector>
#include <gtest/gtest.h>
#include "infrastructure/body_definition_maker.hpp"
#include "infrastructure/body_table.hpp"
#include "infrastructure/function_value_applier.hpp"
#include "infrastructure/invocation_registry.hpp"
#include "infrastructure/node_id_maker.hpp"
#include "infrastructure/node_type_finder.hpp"
#include "infrastructure/primitive_definition_maker.hpp"
#include "infrastructure/tracing_evaluator.hpp"
#include "infrastructure/type_pool.hpp"
#include "value_objects/evaluation_failure.hpp"

namespace {

using owned_t = std::unique_ptr<invocation, invocation_releaser>;
using definition_t = std::shared_ptr<const function_definition>;
using evaluator_t = tracing_evaluator<invocation_registry>;
using body_definition_maker_t =
    body_definition_maker<evaluator_t, node_type_finder, type_pool, body_table, body_table>;

// The evaluator with real bodies, definitions, invocations and the registry. Declared in dependency order: what is
// destroyed last comes first.
struct TracingEvaluatorIntegrationTest : public ::testing::Test {
    type_pool types;
    body_table bodies;
    invocation_registry registry;
    node_id_maker ids;
    node_type_finder type_finder;
    function_value_applier applier;
    primitive_definition_maker primitives;
    evaluator_t sut{registry};
    body_definition_maker_t body_definitions{sut, type_finder, types, bodies, bodies};

    const type* int_type = types.intern(type{.content = std::type_index(typeid(int))});
    const type* constant_type = function_type({}, int_type);
    const type* unary_type = function_type({int_type}, int_type);
    const type* binary_type = function_type({int_type, int_type}, int_type);

    definition_t one = primitives.make_primitive_definition(
        "one", constant_type, [](record&, size_t&, const std::any*) { return std::any(1); });
    definition_t add = primitives.make_primitive_definition(
        "add", binary_type, [](record&, size_t&, const std::any* arguments) {
            return std::any(std::any_cast<int>(arguments[0]) + std::any_cast<int>(arguments[1]));
        });
    definition_t multiply = primitives.make_primitive_definition(
        "multiply", binary_type, [](record&, size_t&, const std::any* arguments) {
            return std::any(std::any_cast<int>(arguments[0]) * std::any_cast<int>(arguments[1]));
        });
    // apply_twice(f, x) = f(f(x)): a higher-order primitive, applying the function it is given.
    definition_t apply_twice = primitives.make_primitive_definition(
        "apply_twice", function_type({unary_type, int_type}, int_type),
        [this](record& owner, size_t& remaining_steps, const std::any* arguments) {
            const function_value applied = std::any_cast<function_value>(arguments[0]);
            const std::any once = applier.apply_function_value(applied, owner, remaining_steps, {arguments[1]});
            return applier.apply_function_value(applied, owner, remaining_steps, {once});
        });

    const type* function_type(std::vector<const type*> parameter_types, const type* return_type) {
        return types.intern(type{.content = function_signature{.parameter_types = std::move(parameter_types),
                                                               .return_type = return_type}});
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
    // increment(y) = add(y, one())
    definition_t make_increment() {
        const std::shared_ptr<body> syntax = std::make_shared<body>(std::vector<const type*>{int_type});
        syntax->set_root(call(*syntax, add, {param(*syntax, 0), call(*syntax, one, {})}));
        return body_definitions.make_body_definition("increment", syntax);
    }
    size_t spent(invocation& made) const {
        size_t steps = 0;
        for (const auto& [id, kept] : made.get_records())
            steps += kept.steps;
        return steps;
    }
};

}

TEST_F(TracingEvaluatorIntegrationTest, ArithmeticOverParamsAndConstants) {
    // (x + 1) * y
    const std::shared_ptr<body> syntax = std::make_shared<body>(std::vector<const type*>{int_type, int_type});
    const node_id sum = call(*syntax, add, {param(*syntax, 0), call(*syntax, one, {})});
    const node_id product = call(*syntax, multiply, {sum, param(*syntax, 1)});
    syntax->set_root(product);
    size_t remaining_steps = 100;
    const owned_t made = sut.evaluate(syntax, {std::any(4), std::any(6)}, remaining_steps);
    EXPECT_EQ(std::any_cast<int>(made->get_record(sum).output), 5);
    EXPECT_EQ(std::any_cast<int>(made->get_record(product).output), 30);
    EXPECT_EQ(made->get_records().size(), syntax->get_nodes().size());
    EXPECT_EQ(remaining_steps, 97u);
    EXPECT_EQ(spent(*made), 3u);
}

TEST_F(TracingEvaluatorIntegrationTest, ACallToABodyMakesAnInvocationOwnedByTheCallsRecord) {
    // model(x) = increment(x) * x
    const definition_t increment = make_increment();
    const std::shared_ptr<body> syntax = std::make_shared<body>(std::vector<const type*>{int_type});
    const node_id incremented = call(*syntax, increment, {param(*syntax, 0)});
    syntax->set_root(call(*syntax, multiply, {incremented, param(*syntax, 0)}));
    size_t remaining_steps = 100;
    const owned_t made = sut.evaluate(syntax, {std::any(4)}, remaining_steps);

    EXPECT_EQ(std::any_cast<int>(made->get_record(syntax->get_root()).output), 20);
    record& call_record = made->get_record(incremented);
    ASSERT_EQ(call_record.subcalls.size(), 1u);
    invocation& subcall = *call_record.subcalls.front();
    EXPECT_EQ(subcall.get_callee().get(), bodies.get(increment.get()));
    EXPECT_EQ(subcall.get_site(), (call_site{.caller = made.get(), .node = incremented}));
    EXPECT_EQ(std::any_cast<int>(subcall.get_arguments().at(0)), 4);
    EXPECT_EQ(std::any_cast<int>(subcall.get_record(subcall.get_callee()->get_root()).output), 5);
}

TEST_F(TracingEvaluatorIntegrationTest, ACallsStepsAreItsOwnCallPlusWhatItsInvocationSpent) {
    const definition_t increment = make_increment();
    const std::shared_ptr<body> syntax = std::make_shared<body>(std::vector<const type*>{int_type});
    const node_id incremented = call(*syntax, increment, {param(*syntax, 0)});
    syntax->set_root(call(*syntax, multiply, {incremented, param(*syntax, 0)}));
    size_t remaining_steps = 100;
    const owned_t made = sut.evaluate(syntax, {std::any(4)}, remaining_steps);

    record& call_record = made->get_record(incremented);
    EXPECT_EQ(spent(*call_record.subcalls.front()), 2u);
    EXPECT_EQ(call_record.steps, 3u);
    EXPECT_EQ(made->get_record(syntax->get_root()).steps, 1u);
    EXPECT_EQ(spent(*made), 4u);
    EXPECT_EQ(remaining_steps, 96u);
}

TEST_F(TracingEvaluatorIntegrationTest, EveryInvocationMadeIsScratchUnderItsBody) {
    const definition_t increment = make_increment();
    const std::shared_ptr<body> syntax = std::make_shared<body>(std::vector<const type*>{int_type});
    const node_id first = call(*syntax, increment, {param(*syntax, 0)});
    syntax->set_root(call(*syntax, increment, {first}));
    size_t remaining_steps = 100;
    const owned_t made = sut.evaluate(syntax, {std::any(4)}, remaining_steps);
    EXPECT_EQ(std::any_cast<int>(made->get_record(syntax->get_root()).output), 6);
    EXPECT_EQ(registry.get_scratch_invocations(bodies.get(increment.get())).size(), 2u);
    EXPECT_EQ(registry.get_scratch_invocations(syntax.get()).size(), 1u);
    EXPECT_TRUE(registry.get_accepted_invocations(syntax.get()).empty());
}

TEST_F(TracingEvaluatorIntegrationTest, AHigherOrderPrimitiveOwnsTheInvocationsOfTheFunctionItApplies) {
    // model(x) = apply_twice(increment, x)
    const definition_t increment = make_increment();
    const std::shared_ptr<body> syntax = std::make_shared<body>(std::vector<const type*>{int_type});
    const node_id applied = call(*syntax, apply_twice, {reference(*syntax, increment), param(*syntax, 0)});
    syntax->set_root(applied);
    size_t remaining_steps = 100;
    const owned_t made = sut.evaluate(syntax, {std::any(4)}, remaining_steps);

    record& call_record = made->get_record(applied);
    EXPECT_EQ(std::any_cast<int>(call_record.output), 6);
    ASSERT_EQ(call_record.subcalls.size(), 2u);
    EXPECT_EQ(std::any_cast<int>(call_record.subcalls[0]->get_arguments().at(0)), 4);
    EXPECT_EQ(std::any_cast<int>(call_record.subcalls[1]->get_arguments().at(0)), 5);
    for (const owned_t& subcall : call_record.subcalls)
        EXPECT_EQ(subcall->get_site(), (call_site{.caller = made.get(), .node = applied}));
    // apply_twice itself, then twice: the call of increment and its two calls.
    EXPECT_EQ(call_record.steps, 7u);
    EXPECT_EQ(remaining_steps, 93u);
}

TEST_F(TracingEvaluatorIntegrationTest, AFunctionValueKeepsItsDefinitionAlive) {
    const std::shared_ptr<body> syntax = std::make_shared<body>(std::vector<const type*>{});
    {
        const definition_t increment = make_increment();
        syntax->set_root(reference(*syntax, increment));
    }
    size_t remaining_steps = 100;
    owned_t made = sut.evaluate(syntax, {}, remaining_steps);
    const function_value output = std::any_cast<function_value>(made->get_record(syntax->get_root()).output);
    made.reset();
    syntax->erase_node(syntax->get_root());
    EXPECT_NE(bodies.get(output.definition.get()), nullptr);
    record owner{.output = {}, .steps = 0, .subcalls = {}};
    EXPECT_EQ(std::any_cast<int>(applier.apply_function_value(output, owner, remaining_steps, {std::any(8)})), 9);
}

TEST_F(TracingEvaluatorIntegrationTest, ABodyDefinitionLeavesTheBodyTableWhenNothingNamesIt) {
    const function_definition* watched = nullptr;
    {
        const definition_t increment = make_increment();
        watched = increment.get();
        EXPECT_NE(bodies.get(watched), nullptr);
    }
    EXPECT_EQ(bodies.get(watched), nullptr);
}

TEST_F(TracingEvaluatorIntegrationTest, AnInvocationOutlivesTheDefinitionOfItsBody) {
    owned_t made;
    {
        const definition_t increment = make_increment();
        size_t remaining_steps = 100;
        record owner{.output = {}, .steps = 0, .subcalls = {}};
        const std::any argument = 4;
        increment->callable(owner, remaining_steps, &argument);
        made = std::move(owner.subcalls.front());
    }
    EXPECT_EQ(std::any_cast<int>(made->get_record(made->get_callee()->get_root()).output), 5);
}

TEST_F(TracingEvaluatorIntegrationTest, RunningOutOfStepsAtAnyDepthThrowsAndLeavesNoInvocation) {
    // model(x) = apply_twice(increment, x) * x spends 8 steps.
    const definition_t increment = make_increment();
    const std::shared_ptr<body> syntax = std::make_shared<body>(std::vector<const type*>{int_type});
    const node_id applied = call(*syntax, apply_twice, {reference(*syntax, increment), param(*syntax, 0)});
    syntax->set_root(call(*syntax, multiply, {applied, param(*syntax, 0)}));
    for (size_t step_budget = 0; step_budget < 8; ++step_budget) {
        size_t remaining_steps = step_budget;
        try {
            sut.evaluate(syntax, {std::any(4)}, remaining_steps);
            FAIL() << "budget " << step_budget;
        } catch (const evaluation_failure& failure) {
            EXPECT_EQ(failure.reason, evaluation_failure::reason_t::step_budget_exhausted);
        }
        EXPECT_EQ(remaining_steps, 0u);
        EXPECT_TRUE(registry.get_scratch_invocations(syntax.get()).empty());
        EXPECT_TRUE(registry.get_scratch_invocations(bodies.get(increment.get())).empty());
    }
    size_t remaining_steps = 8;
    const owned_t made = sut.evaluate(syntax, {std::any(4)}, remaining_steps);
    EXPECT_EQ(std::any_cast<int>(made->get_record(syntax->get_root()).output), 24);
    EXPECT_EQ(remaining_steps, 0u);
}

TEST_F(TracingEvaluatorIntegrationTest, ABodysTypeIsReadOffItsSyntax) {
    const definition_t increment = make_increment();
    EXPECT_EQ(increment->function_type, unary_type);
    const std::shared_ptr<body> syntax = std::make_shared<body>(std::vector<const type*>{int_type});
    syntax->set_root(reference(*syntax, increment));
    const definition_t returns_function = body_definitions.make_body_definition("returns_function", syntax);
    EXPECT_EQ(returns_function->function_type, function_type({int_type}, unary_type));
}
