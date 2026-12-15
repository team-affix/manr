#ifndef SIGNATURE_FINDER_HPP
#define SIGNATURE_FINDER_HPP

#include "value_objects/cut.hpp"
#include "value_objects/cut_region.hpp"
#include "value_objects/function_signature.hpp"

// Finds the signature of a function that could stand in for a cut: it takes the cut's inputs, the edges, then the
// expression's arguments if the cut reads them.
struct signature_finder {
    function_signature find_signature(const cut& searched, const cut_region& region) const;
};

#endif
