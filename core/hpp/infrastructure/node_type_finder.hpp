#ifndef NODE_TYPE_FINDER_HPP
#define NODE_TYPE_FINDER_HPP

#include "infrastructure/body.hpp"
#include "value_objects/node_id.hpp"
#include "value_objects/type.hpp"

// Finds the type of the value a node gives: a param's is its parameter's, a call's is what its definition returns, a
// reference's is its definition's function type.
struct node_type_finder {
    const type* find_type(const body& syntax, node_id id) const;
};

#endif
