#ifndef DAG_NODE_FREER_HPP
#define DAG_NODE_FREER_HPP

#include <optional>
#include <variant>
#include <vector>
#include "value_objects/dag_usage.hpp"
#include "value_objects/expression.hpp"
#include "value_objects/node.hpp"
#include "value_objects/node_id.hpp"

// Frees a node of shared syntax if nothing uses it: it is unindexed as a call (a helper losing its last call is
// unlisted whole), it leaves its expression and the lists, and
// each of its children loses the usage it gave, one per slot, and is freed in turn if that was its last. Returns the
// nodes freed, each before its children; none if the node is still used. A freed node's records are its writer's to
// drop.
template<typename IGetUsages, typename IUnindexCall, typename IEraseNode, typename IEraseUsage>
struct dag_node_freer {
    dag_node_freer(IGetUsages& get_usages, IUnindexCall& unindex_call, IEraseNode& erase_node,
                   IEraseUsage& erase_usage);
    std::vector<node_id> try_free_node(expression& e, node_id id);
private:
    void visit_node(expression& e, node_id id, std::vector<node_id>& freed);
    IGetUsages& get_usages_;
    IUnindexCall& unindex_call_;
    IEraseNode& erase_node_;
    IEraseUsage& erase_usage_;
};

#define DAG_NODE_FREER_TEMPLATE                                                                                      \
    template<typename IGetUsages, typename IUnindexCall, typename IEraseNode, typename IEraseUsage>
#define DAG_NODE_FREER                                                                                               \
    dag_node_freer<IGetUsages, IUnindexCall, IEraseNode, IEraseUsage>

DAG_NODE_FREER_TEMPLATE
DAG_NODE_FREER::dag_node_freer(IGetUsages& get_usages, IUnindexCall& unindex_call, IEraseNode& erase_node,
                               IEraseUsage& erase_usage)
    : get_usages_(get_usages)
    , unindex_call_(unindex_call)
    , erase_node_(erase_node)
    , erase_usage_(erase_usage) {}

DAG_NODE_FREER_TEMPLATE
std::vector<node_id> DAG_NODE_FREER::try_free_node(expression& e, node_id id) {
    std::vector<node_id> freed;
    visit_node(e, id, freed);
    return freed;
}

// A child read in two slots is freed only once the second usage goes. Recursive.
DAG_NODE_FREER_TEMPLATE
void DAG_NODE_FREER::visit_node(expression& e, node_id id, std::vector<node_id>& freed) {
    const bool used = !get_usages_.get_usages(id).empty();
    if (used) return;
    unindex_call_.unindex_call(e, id);
    const node taken = std::move(e.nodes.extract(id).mapped());
    erase_node_.erase_node(id);
    freed.push_back(id);
    const node::call* const call = std::get_if<node::call>(&taken.content);
    if (call == nullptr) return;
    for (size_t slot = 0; slot < call->children.size(); ++slot) {
        erase_usage_.erase_usage(call->children[slot], dag_usage{.parent = id, .slot = slot});
        visit_node(e, call->children[slot], freed);
    }
}

#undef DAG_NODE_FREER_TEMPLATE
#undef DAG_NODE_FREER

#endif
