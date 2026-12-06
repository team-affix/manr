#include "infrastructure/cut_region_finder.hpp"

#include <variant>
#include "value_objects/node.hpp"
#include "debug_assert.hpp"

cut_region cut_region_finder::find_region(const cut& found) const {
    const set_t frontier(found.frontier.begin(), found.frontier.end());
    cut_region region{.interior = {}, .edges = {}, .reads_arguments = false};
    DEBUG_ASSERT(!frontier.contains(found.root));
    visit_node(*found.body, found.root, frontier, region);
    DEBUG_ASSERT(region.edges.size() == found.frontier.size());
    return region;
}

void cut_region_finder::visit_node(const body& syntax, node_id id, const set_t& frontier, cut_region& region) const {
    if (frontier.contains(id)) {
        region.edges.push_back(id);
        return;
    }
    region.interior.push_back(id);
    const node::call* call = std::get_if<node::call>(&syntax.get_node(id).content);
    const bool leaf = call == nullptr || call->children.empty();
    if (leaf) {
        region.reads_arguments = true;
        return;
    }
    for (const node_id child : call->children)
        visit_node(syntax, child, frontier, region);
}
