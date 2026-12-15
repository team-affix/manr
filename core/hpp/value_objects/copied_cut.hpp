#ifndef COPIED_CUT_HPP
#define COPIED_CUT_HPP

#include <compare>
#include <memory>
#include <utility>
#include <vector>
#include "value_objects/function_definition.hpp"
#include "value_objects/node_id.hpp"

// A helper made from a copy of a cut: its definition, each interior node paired with its copy in the helper, in the
// interior's order, and the helper's param node for each edge, in the edges' order.
struct copied_cut {
    std::shared_ptr<const function_definition> helper;
    std::vector<std::pair<node_id, node_id>> copied;
    std::vector<node_id> edge_params;
    auto operator<=>(const copied_cut&) const = default;
};

#endif
