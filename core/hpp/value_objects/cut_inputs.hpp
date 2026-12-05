#ifndef CUT_INPUTS_HPP
#define CUT_INPUTS_HPP

#include <compare>
#include <memory>
#include <vector>
#include "value_objects/node_position.hpp"

// What a cut reads: the frontier positions its severed edges reach, one input each, in the order a left-to-right walk
// from the root reaches them; then, if the cut contains a leaf, every argument of its body. Input `i` of a replacement
// is `edges[i]` for `i < edges.size()`, and argument `i - edges.size()` after that.
struct cut_inputs {
    std::vector<std::shared_ptr<const node_position>> edges;
    bool reads_arguments;
    auto operator<=>(const cut_inputs&) const = default;
};

#endif
