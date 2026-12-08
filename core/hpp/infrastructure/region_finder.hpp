#ifndef REGION_FINDER_HPP
#define REGION_FINDER_HPP

#include <unordered_set>
#include "value_objects/cut.hpp"
#include "value_objects/cut_region.hpp"
#include "value_objects/expression.hpp"
#include "value_objects/node_id.hpp"

// Finds what a cut covers by walking its expression from the cut's root down to its frontier.
struct region_finder {
    cut_region find_region(const cut& searched) const;
private:
    using set_t = std::unordered_set<node_id>;

    void visit_node(const expression& e, node_id id, const set_t& frontier, cut_region& region) const;
};

#endif
