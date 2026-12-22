#ifndef EXPRESSION_COLUMN_EVALUATOR_HPP
#define EXPRESSION_COLUMN_EVALUATOR_HPP

#include <map>
#include <vector>
#include "value_objects/bit_column.hpp"
#include "value_objects/expression.hpp"
#include "value_objects/node_id.hpp"

// Evaluates an expression on whole argument columns and gives the column of every node its roots reach, keeping no
// record, no trace and no steps. A param gives its argument; a call of a primitive runs the primitive's callable on its
// children's columns, with a record of its own that is dropped and no step limit; a call of a body evaluates the body
// on its children's columns and gives its first root's column. A node that several parents read is evaluated once.
struct expression_column_evaluator {
    expression_column_evaluator();
    std::map<node_id, bit_column> evaluate_columns(const expression& e, const std::vector<bit_column>& arguments) const;
private:
    const bit_column& evaluate_node(const expression& e, node_id id, const std::vector<bit_column>& arguments,
                                    std::map<node_id, bit_column>& evaluated) const;
};

#endif
