#include "infrastructure/region_finder.hpp"

#include <variant>
#include "value_objects/node.hpp"
#include "debug_assert.hpp"

cut_region region_finder::find_region(const cut& searched) const {
    const set_t frontier(searched.frontier.begin(), searched.frontier.end());
    cut_region region{.interior = {}, .edges = {}, .reads_arguments = false};
    DEBUG_ASSERT(!frontier.contains(searched.root));
    visit_node(*searched.expression, searched.root, frontier, region);
    DEBUG_ASSERT(region.edges.size() == searched.frontier.size());
    return region;
}

void region_finder::visit_node(const expression& e, node_id id, const set_t& frontier, cut_region& region) const {
    if (frontier.contains(id)) {
        region.edges.push_back(id);
        return;
    }
    region.interior.push_back(id);
    const node::call* call = std::get_if<node::call>(&e.nodes.at(id).content);
    const bool leaf = call == nullptr || call->children.empty();
    if (leaf) {
        region.reads_arguments = true;
        return;
    }
    for (const node_id child : call->children)
        visit_node(e, child, frontier, region);
}
