#ifndef CUT_HPP
#define CUT_HPP

#include <compare>
#include <vector>
#include "value_objects/function_definition.hpp"
#include "value_objects/node.hpp"

// A connected set of nodes within one body: everything under `top`, stopping at the `frontier` nodes, which stay
// outside. The edges into the frontier are severed and become the cut's explicit inputs.
struct cut {
    const function_definition* body;
    const node* top;
    std::vector<const node*> frontier;
    auto operator<=>(const cut&) const = default;
};

#endif
