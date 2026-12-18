#ifndef PLAIN_EVALUATOR_HPP
#define PLAIN_EVALUATOR_HPP

#include <unordered_map>
#include <vector>
#include "value_objects/columns.hpp"
#include "value_objects/expression.hpp"
#include "value_objects/node_id.hpp"

// Evaluates an expression on the argument bits of some rows and gives what each of its roots gives there, keeping
// nothing: no record, no trace and no steps, for inference and for testing a candidate, which only need the outputs.
// A param gives its argument's column; a call of a body is evaluated plainly inside, on its children's columns; a call
// of a primitive runs the primitive's callable on a record of its own, which is dropped, with no step limit. A node
// that several parents read is evaluated once.
struct plain_evaluator {
    std::vector<std::vector<bool>> evaluate(const expression& e, const columns& arguments) const;
private:
    using columns_t = std::unordered_map<node_id, std::vector<bool>>;

    const std::vector<bool>& evaluate_node(const expression& e, node_id id, const columns& arguments,
                                           columns_t& evaluated) const;
};

#endif
