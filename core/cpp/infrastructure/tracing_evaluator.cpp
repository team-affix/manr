#include "infrastructure/tracing_evaluator.hpp"

#include <utility>
#include <variant>
#include "value_objects/function_value.hpp"
#include "value_objects/node.hpp"

std::unique_ptr<evaluation> tracing_evaluator::evaluate(std::shared_ptr<const expression> e,
                                                        std::vector<std::any> arguments,
                                                        size_t& remaining_steps) const {
    const node_id root = e->root;
    std::unique_ptr<evaluation> made = std::make_unique<evaluation>(
        evaluation{.expression = std::move(e), .arguments = std::move(arguments), .records = {}});
    evaluate_node(*made, root, remaining_steps);
    return made;
}

std::any tracing_evaluator::evaluate_node(evaluation& made, node_id id, size_t& remaining_steps) const {
    const node& evaluated = made.expression->nodes.at(id);
    if (const node::param* param = std::get_if<node::param>(&evaluated.content)) {
        std::any output = made.arguments.at(param->index);
        made.records.emplace(id, record{.output = output, .steps = 0, .evaluations = {}});
        return output;
    }
    if (const node::reference* reference = std::get_if<node::reference>(&evaluated.content)) {
        std::any output = function_value{.definition = reference->definition, .captured = {}};
        made.records.emplace(id, record{.output = output, .steps = 0, .evaluations = {}});
        return output;
    }
    const node::call& call = std::get<node::call>(evaluated.content);
    std::vector<std::any> values;
    values.reserve(call.children.size());
    for (const node_id child : call.children)
        values.push_back(evaluate_node(made, child, remaining_steps));
    record computed{.output = {}, .steps = 0, .evaluations = {}};
    computed.output = call.definition->callable(computed, remaining_steps, values.data());
    std::any output = computed.output;
    made.records.emplace(id, std::move(computed));
    return output;
}
