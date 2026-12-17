#ifndef DAG_REGION_FINDER_HPP
#define DAG_REGION_FINDER_HPP

#include <unordered_set>
#include <variant>
#include "value_objects/cut.hpp"
#include "value_objects/cut_region.hpp"
#include "value_objects/dag_walk.hpp"
#include "value_objects/expression.hpp"
#include "value_objects/node.hpp"
#include "debug_assert.hpp"

// Finds what a cut of shared syntax covers: its interior is every node under its root, the root included, down to
// the frontier, each once, before its children; its edges are its frontier nodes in the order a walk from the root
// first meets them, which is the order of the cut's inputs; and it reads the arguments if its interior holds a leaf.
template<typename IWalkNodes>
struct dag_region_finder {
    dag_region_finder(IWalkNodes& walk_nodes);
    cut_region find_region(const cut& searched) const;
private:
    IWalkNodes& walk_nodes_;
};

#define DAG_REGION_FINDER_TEMPLATE template<typename IWalkNodes>
#define DAG_REGION_FINDER dag_region_finder<IWalkNodes>

DAG_REGION_FINDER_TEMPLATE
DAG_REGION_FINDER::dag_region_finder(IWalkNodes& walk_nodes)
    : walk_nodes_(walk_nodes) {}

DAG_REGION_FINDER_TEMPLATE
cut_region DAG_REGION_FINDER::find_region(const cut& searched) const {
    const std::unordered_set<node_id> frontier(searched.frontier.begin(), searched.frontier.end());
    DEBUG_ASSERT(!frontier.contains(searched.root));
    dag_walk walked = walk_nodes_.walk_nodes(*searched.expression, searched.root, frontier);
    DEBUG_ASSERT(walked.stopped.size() == searched.frontier.size());
    cut_region region{.interior = std::move(walked.inside), .edges = std::move(walked.stopped),
                      .reads_arguments = false};
    for (const node_id inside : region.interior) {
        const node::call* const call = std::get_if<node::call>(&searched.expression->nodes.at(inside).content);
        const bool leaf = call == nullptr || call->children.empty();
        if (!leaf) continue;
        region.reads_arguments = true;
        break;
    }
    return region;
}

#undef DAG_REGION_FINDER_TEMPLATE
#undef DAG_REGION_FINDER

#endif
