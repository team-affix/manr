#ifndef TRACING_EVALUATOR_HPP
#define TRACING_EVALUATOR_HPP

#include <any>
#include <cstddef>
#include <memory>
#include <utility>
#include <variant>
#include <vector>
#include "infrastructure/body.hpp"
#include "infrastructure/invocation.hpp"
#include "infrastructure/invocation_releaser.hpp"
#include "value_objects/function_value.hpp"
#include "value_objects/node.hpp"
#include "value_objects/node_id.hpp"
#include "value_objects/record.hpp"

// Runs a body on arguments and returns the invocation it made: a record for every node. A call runs its definition's
// callable, whatever the definition is, handing it the record being computed, so the invocations made there are owned
// by it; the record's steps are what the counter dropped by while the callable ran. Only a body's own callable calls
// this.
template<typename IMakeInvocation>
struct tracing_evaluator {
    tracing_evaluator(IMakeInvocation& make_invocation);
    std::unique_ptr<invocation, invocation_releaser> evaluate(const std::shared_ptr<const body>& callee,
                                                              std::vector<std::any> arguments,
                                                              size_t& remaining_steps);
private:
    std::any evaluate_node(invocation& made, node_id id, size_t& remaining_steps);

    IMakeInvocation& make_invocation_;
};

#define TRACING_EVALUATOR_TEMPLATE template<typename IMakeInvocation>
#define TRACING_EVALUATOR tracing_evaluator<IMakeInvocation>

TRACING_EVALUATOR_TEMPLATE
TRACING_EVALUATOR::tracing_evaluator(IMakeInvocation& make_invocation)
    : make_invocation_(make_invocation) {}

TRACING_EVALUATOR_TEMPLATE
std::unique_ptr<invocation, invocation_releaser> TRACING_EVALUATOR::evaluate(
    const std::shared_ptr<const body>& callee, std::vector<std::any> arguments, size_t& remaining_steps) {
    std::unique_ptr<invocation, invocation_releaser> made =
        make_invocation_.make_invocation(callee, std::move(arguments));
    evaluate_node(*made, callee->get_root(), remaining_steps);
    return made;
}

TRACING_EVALUATOR_TEMPLATE
std::any TRACING_EVALUATOR::evaluate_node(invocation& made, node_id id, size_t& remaining_steps) {
    const node& e = made.get_callee()->get_node(id);
    if (const node::param* param = std::get_if<node::param>(&e.content)) {
        std::any output = made.get_arguments().at(param->index);
        made.place_record(id, record{.output = output, .steps = 0, .subcalls = {}});
        return output;
    }
    if (const node::reference* reference = std::get_if<node::reference>(&e.content)) {
        std::any output = function_value{.definition = reference->definition, .captured = {}};
        made.place_record(id, record{.output = output, .steps = 0, .subcalls = {}});
        return output;
    }

    const node::call& call = std::get<node::call>(e.content);
    std::vector<std::any> values;
    values.reserve(call.children.size());
    for (const node_id child : call.children)
        values.push_back(evaluate_node(made, child, remaining_steps));
    record computed{.output = {}, .steps = 0, .subcalls = {}};
    const size_t steps_before = remaining_steps;
    computed.output = call.definition->callable(computed, remaining_steps, values.data());
    computed.steps = steps_before - remaining_steps;
    std::any output = computed.output;
    made.place_record(id, std::move(computed));
    return output;
}

#undef TRACING_EVALUATOR_TEMPLATE
#undef TRACING_EVALUATOR

#endif
