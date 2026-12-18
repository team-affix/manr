#include "infrastructure/plain_evaluator.hpp"

#include <cstddef>
#include <limits>
#include <utility>
#include <variant>
#include "value_objects/evaluation.hpp"
#include "value_objects/function_definition.hpp"
#include "value_objects/node.hpp"
#include "debug_assert.hpp"

std::vector<std::vector<bool>> plain_evaluator::evaluate(const expression& e, const columns& arguments) const {
    DEBUG_ASSERT(arguments.bits.size() == e.parameter_count);
    columns_t evaluated;
    std::vector<std::vector<bool>> given;
    for (const node_id root : e.roots)
        given.push_back(evaluate_node(e, root, arguments, evaluated));
    return given;
}

const std::vector<bool>& plain_evaluator::evaluate_node(const expression& e, node_id id, const columns& arguments,
                                                        columns_t& evaluated) const {
    const columns_t::const_iterator known = evaluated.find(id);
    if (known != evaluated.end()) return known->second;
    const node& evaluating = e.nodes.at(id);
    const node::param* const param = std::get_if<node::param>(&evaluating.content);
    if (param != nullptr) return evaluated.emplace(id, arguments.bits.at(param->index)).first->second;
    const node::call& call = std::get<node::call>(evaluating.content);
    columns children{.row_count = arguments.row_count, .bits = {}};
    for (const node_id child : call.children)
        children.bits.push_back(evaluate_node(e, child, arguments, evaluated));
    const function_definition& definition = *call.definition;
    if (definition.expression != nullptr)
        return evaluated.emplace(id, std::move(evaluate(*definition.expression, children).front())).first->second;
    record dropped{.outputs = {}, .steps = 0, .evaluations = {}};
    size_t unlimited = std::numeric_limits<size_t>::max();
    return evaluated.emplace(id, definition.callable(dropped, unlimited, children)).first->second;
}
