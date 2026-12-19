#ifndef PLAIN_EVALUATOR_HPP
#define PLAIN_EVALUATOR_HPP

#include <cstddef>
#include <limits>
#include <unordered_map>
#include <variant>
#include <vector>
#include "value_objects/bit_column.hpp"
#include "value_objects/columns.hpp"
#include "value_objects/evaluation.hpp"
#include "value_objects/expression.hpp"
#include "value_objects/function_definition.hpp"
#include "value_objects/node.hpp"
#include "value_objects/node_id.hpp"
#include "debug_assert.hpp"

// Evaluates an expression on the argument bits of one row and gives the bit each of its roots gives there, keeping
// nothing: no record, no trace and no steps, for inference and for testing a candidate, which only need the outputs
// and may stop at the first row that is wrong. A param gives its argument; a call of a body is evaluated plainly
// inside, on its children's bits; a call of a primitive runs the primitive's callable on a one-row column, with a
// record of its own that is dropped and no step limit. A node that several parents read is evaluated once.
template<typename IReadBit>
struct plain_evaluator {
    plain_evaluator(IReadBit& read_bit);
    std::vector<bool> evaluate(const expression& e, const std::vector<bool>& arguments) const;
private:
    using bits_t = std::unordered_map<node_id, bool>;

    bool evaluate_node(const expression& e, node_id id, const std::vector<bool>& arguments, bits_t& evaluated) const;

    IReadBit& read_bit_;
};

#define PLAIN_EVALUATOR_TEMPLATE template<typename IReadBit>
#define PLAIN_EVALUATOR plain_evaluator<IReadBit>

PLAIN_EVALUATOR_TEMPLATE
PLAIN_EVALUATOR::plain_evaluator(IReadBit& read_bit)
    : read_bit_(read_bit) {}

PLAIN_EVALUATOR_TEMPLATE
std::vector<bool> PLAIN_EVALUATOR::evaluate(const expression& e, const std::vector<bool>& arguments) const {
    DEBUG_ASSERT(arguments.size() == e.parameter_count);
    bits_t evaluated;
    std::vector<bool> given;
    for (const node_id root : e.roots)
        given.push_back(evaluate_node(e, root, arguments, evaluated));
    return given;
}

// Recursive.
PLAIN_EVALUATOR_TEMPLATE
bool PLAIN_EVALUATOR::evaluate_node(const expression& e, node_id id, const std::vector<bool>& arguments,
                                    bits_t& evaluated) const {
    const typename bits_t::const_iterator known = evaluated.find(id);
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
        column.bits.push_back(bit_column::pack(std::vector<bool>{child}));
    record dropped{.outputs = {}, .steps = 0, .evaluations = {}};
    size_t unlimited = std::numeric_limits<size_t>::max();
    const bit_column given = definition.callable(dropped, unlimited, column);
    return evaluated.emplace(id, read_bit_.read_bit(given, 0)).first->second;
}

#undef PLAIN_EVALUATOR_TEMPLATE
#undef PLAIN_EVALUATOR

#endif
