#include "infrastructure/tracing_evaluator.hpp"
#include <utility>
#include <variant>
#include "value_objects/node.hpp"


std::unique_ptr<evaluation> tracing_evaluator::evaluate(std::shared_ptr<const expression> e,
                                                        std::vector<bool> arguments,
                                                        size_t& remaining_steps) const {
    std::unique_ptr<evaluation> made = std::make_unique<evaluation>(
        evaluation{.expression = std::move(e), .arguments = std::move(arguments), .records = {}, .owners = {}});
    for (const node_id root : made->expression->roots)
        evaluate_node(*made, root, remaining_steps);
    return made;
}

bool tracing_evaluator::evaluate_node(evaluation& made, node_id id, size_t& remaining_steps) const {
    const node& evaluated = made.expression->nodes.at(id);
    if (const node::param* param = std::get_if<node::param>(&evaluated.content)) {
        const bool output = made.arguments.at(param->index);
        made.records.emplace(id, record{.output = output, .steps = 0, .evaluations = {}});
        return output;
    }
    const node::call& call = std::get<node::call>(evaluated.content);
    std::vector<bool> values;
    values.reserve(call.children.size());
    for (const node_id child : call.children)
        values.push_back(evaluate_node(made, child, remaining_steps));
    record computed{.output = false, .steps = 0, .evaluations = {}};
    computed.output = call.definition->callable(computed, remaining_steps, values);
    const bool output = computed.output;
    if (!computed.evaluations.empty()) made.owners.insert(id);
    made.records.emplace(id, std::move(computed));
    return output;
}
