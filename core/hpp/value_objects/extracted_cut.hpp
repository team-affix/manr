#ifndef EXTRACTED_CUT_HPP
#define EXTRACTED_CUT_HPP

#include <compare>
#include <memory>
#include <utility>
#include <vector>
#include "value_objects/cut_call.hpp"
#include "value_objects/function_definition.hpp"
#include "value_objects/node_id.hpp"

// What extracting a cut did to syntax: the helper made from the cut, the call put where the cut was, each interior
// node paired with its copy in the helper, in the interior's order, and the helper's param node for each edge, in the
// edges' order.
struct extracted_cut {
    std::shared_ptr<const function_definition> helper;
    cut_call call;
    std::vector<std::pair<node_id, node_id>> copied;
    std::vector<node_id> edge_params;
    auto operator<=>(const extracted_cut&) const = default;
};

#endif
