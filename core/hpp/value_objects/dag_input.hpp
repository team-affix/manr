#ifndef DAG_INPUT_HPP
#define DAG_INPUT_HPP

#include <compare>
#include <variant>
#include "value_objects/node.hpp"
#include "value_objects/node_id.hpp"

// What one param of a body written into an expression stands for: a node the expression already has, which the
// written body shares, or a param of the expression, which is made new where the body reads it.
struct dag_input {
    std::variant<node_id, node::param> source;
    auto operator<=>(const dag_input&) const = default;
};

#endif
