#include "infrastructure/dag_tracing_evaluator.hpp"
#include <utility>
#include <variant>
#include "value_objects/node.hpp"
#include "debug_assert.hpp"

std::unique_ptr<evaluation> dag_tracing_evaluator::evaluate(std::shared_ptr<const expression> e, columns arguments,
                                                            size_t& remaining_steps) const {
    DEBUG_ASSERT(arguments.bits.size() == e->parameter_count);
    std::unique_ptr<evaluation> made = std::make_unique<evaluation>(
        evaluation{.expression = std::move(e), .arguments = std::move(arguments), .records = {}, .owners = {}});
    for (const node_id root : made->expression->roots)
        evaluate_node(*made, root, remaining_steps);
    return made;
}

// Recursive.
const std::vector<bool>& dag_tracing_evaluator::evaluate_node(evaluation& made, node_id id,
                                                              size_t& remaining_steps) const {
    const auto evaluated_before = made.records.find(id);
    if (evaluated_before != made.records.end()) return evaluated_before->second.outputs;
    const node& evaluated = made.expression->nodes.at(id);
    if (const node::param* param = std::get_if<node::param>(&evaluated.content)) {
        const std::vector<bool>& argument = made.arguments.bits.at(param->index);
        DEBUG_ASSERT(argument.size() == made.arguments.row_count);
        return made.records.emplace(id, record{.outputs = argument, .steps = 0, .evaluations = {}})
            .first->second.outputs;
    }
    const node::call& call = std::get<node::call>(evaluated.content);
    columns values{.row_count = made.arguments.row_count, .bits = {}};
    values.bits.reserve(call.children.size());
    for (const node_id child : call.children)
        values.bits.push_back(evaluate_node(made, child, remaining_steps));
    record computed{.outputs = {}, .steps = 0, .evaluations = {}};
    computed.outputs = call.definition->callable(computed, remaining_steps, values);
    DEBUG_ASSERT(computed.outputs.size() == made.arguments.row_count);
    if (!computed.evaluations.empty()) made.owners.insert(id);
    return made.records.emplace(id, std::move(computed)).first->second.outputs;
}
