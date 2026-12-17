#include "infrastructure/dag_node_walker.hpp"
#include <variant>
#include "value_objects/node.hpp"
#include "debug_assert.hpp"

dag_walk dag_node_walker::walk_nodes(const expression& e, node_id root, const std::unordered_set<node_id>& stops,
                                     size_t limit) const {
    dag_walk walked{.inside = {}, .stopped = {}};
    set_t visited;
    visit_node(e, root, stops, limit, visited, walked);
    return walked;
}

// Recursive.
void dag_node_walker::visit_node(const expression& e, node_id id, const set_t& stops, size_t limit, set_t& visited,
                                 dag_walk& walked) const {
    const bool full = walked.inside.size() >= limit;
    if (full) return;
    const bool first_visit = visited.insert(id).second;
    if (!first_visit) return;
    if (stops.contains(id)) {
        walked.stopped.push_back(id);
        return;
    }
    walked.inside.push_back(id);
    const node::call* const call = std::get_if<node::call>(&e.nodes.at(id).content);
    if (call == nullptr) return;
    for (const node_id child : call->children)
        visit_node(e, child, stops, limit, visited, walked);
}
