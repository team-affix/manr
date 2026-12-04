#ifndef CUT_INPUTS_HPP
#define CUT_INPUTS_HPP

#include <compare>
#include <vector>
#include "value_objects/node.hpp"

// What a cut reads: the frontier nodes its severed edges reach, each once, in the order a left-to-right walk from the
// top first reaches them; then, if the cut contains a leaf, every argument of its body. Input `i` of a replacement is
// `edges[i]` for `i < edges.size()`, and argument `i - edges.size()` after that.
struct cut_inputs {
    std::vector<const node*> edges;
    bool reads_arguments;
    auto operator<=>(const cut_inputs&) const = default;
};

#endif
