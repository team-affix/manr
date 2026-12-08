#ifndef TYPE_FINDER_HPP
#define TYPE_FINDER_HPP

#include "value_objects/expression.hpp"
#include "value_objects/node_id.hpp"
#include "value_objects/type.hpp"

// Finds the type of the value a node gives: a param's is its parameter's, a call's is what its definition returns, a
// reference's is its definition's function type.
struct type_finder {
    const type* find_type(const expression& e, node_id id) const;
};

#endif
