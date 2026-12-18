#ifndef PLAIN_EVALUATOR_HPP
#define PLAIN_EVALUATOR_HPP

#include <unordered_map>
#include <vector>
#include "value_objects/expression.hpp"
#include "value_objects/node_id.hpp"

// Evaluates an expression on the argument bits of one row and gives the bit each of its roots gives there, keeping
// nothing: no record, no trace and no steps, for inference and for testing a candidate, which only need the outputs
// and may stop at the first row that is wrong. A param gives its argument; a call of a body is evaluated plainly
// inside, on its children's bits; a call of a primitive runs the primitive's callable on a one-row column, with a
// record of its own that is dropped and no step limit. A node that several parents read is evaluated once.
struct plain_evaluator {
    std::vector<bool> evaluate(const expression& e, const std::vector<bool>& arguments) const;
private:
    using bits_t = std::unordered_map<node_id, bool>;

    bool evaluate_node(const expression& e, node_id id, const std::vector<bool>& arguments, bits_t& evaluated) const;
};

#endif
