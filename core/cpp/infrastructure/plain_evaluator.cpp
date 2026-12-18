#include "infrastructure/plain_evaluator.hpp"

#include <cstddef>
#include <limits>
#include <variant>
#include "value_objects/columns.hpp"
#include "value_objects/evaluation.hpp"
#include "value_objects/function_definition.hpp"
#include "value_objects/node.hpp"
#include "debug_assert.hpp"

std::vector<bool> plain_evaluator::evaluate(const expression& e, const std::vector<bool>& arguments) const {
    DEBUG_ASSERT(arguments.size() == e.parameter_count);
    bits_t evaluated;
    std::vector<bool> given;
    for (const node_id root : e.roots)
        given.push_back(evaluate_node(e, root, arguments, evaluated));
    return given;
}

bool plain_evaluator::evaluate_node(const expression& e, node_id id, const std::vector<bool>& arguments,
                                    bits_t& evaluated) const {
    const bits_t::const_iterator known = evaluated.find(id);
    if (known != evaluated.end()) return known->second;
    const node& evaluating = e.nodes.at(id);
    const node::param* const param = std::get_if<node::param>(&evaluating.content);
    if (param != nullptr) return evaluated.emplace(id, arguments.at(param->index)).first->second;
    const node::call& call = std::get<node::call>(evaluating.content);
    std::vector<bool> children;
    for (const node_id child : call.children)
        children.push_back(evaluate_node(e, child, arguments, evaluated));
    const function_definition& definition = *call.definition;
    if (definition.expression != nullptr)
        return evaluated.emplace(id, evaluate(*definition.expression, children).front()).first->second;
    columns column{.row_count = 1, .bits = {}};
    for (const bool child : children)
        column.bits.push_back(std::vector<bool>{child});
    record dropped{.outputs = {}, .steps = 0, .evaluations = {}};
    size_t unlimited = std::numeric_limits<size_t>::max();
    return evaluated.emplace(id, definition.callable(dropped, unlimited, column).front()).first->second;
}
