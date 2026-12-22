#include "infrastructure/expression_column_evaluator.hpp"
#include <cstddef>
#include <limits>
#include <variant>
#include "value_objects/columns.hpp"
#include "value_objects/evaluation.hpp"
#include "value_objects/function_definition.hpp"
#include "value_objects/node.hpp"
#include "debug_assert.hpp"

expression_column_evaluator::expression_column_evaluator() {}

std::map<node_id, bit_column> expression_column_evaluator::evaluate_columns(
    const expression& e, const std::vector<bit_column>& arguments) const {
    std::map<node_id, bit_column> evaluated;
    for (const node_id root : e.roots)
        evaluate_node(e, root, arguments, evaluated);
    return evaluated;
}

// Recursive: one level per node below.
const bit_column& expression_column_evaluator::evaluate_node(const expression& e, node_id id,
                                                             const std::vector<bit_column>& arguments,
                                                             std::map<node_id, bit_column>& evaluated) const {
    const auto found = evaluated.find(id);
    if (found != evaluated.end()) return found->second;
    const node& held = e.nodes.at(id);
    if (const node::param* const param = std::get_if<node::param>(&held.content))
        return evaluated.emplace(id, arguments.at(param->index)).first->second;
    const node::call& call = std::get<node::call>(held.content);
    DEBUG_ASSERT(!arguments.empty() || call.children.empty());
    std::vector<bit_column> children;
    for (const node_id child : call.children)
        children.push_back(evaluate_node(e, child, arguments, evaluated));
    const size_t row_count = arguments.empty() ? 0 : arguments.front().row_count;
    if (call.definition->expression != nullptr) {
        const std::map<node_id, bit_column> inside = evaluate_columns(*call.definition->expression, children);
        return evaluated.emplace(id, inside.at(call.definition->expression->roots.front())).first->second;
    }
    record scratch{.outputs = {}, .steps = 0, .evaluations = {}};
    size_t remaining_steps = std::numeric_limits<size_t>::max();
    const columns given{.row_count = row_count, .bits = std::move(children)};
    return evaluated.emplace(id, call.definition->callable(scratch, remaining_steps, given)).first->second;
}
