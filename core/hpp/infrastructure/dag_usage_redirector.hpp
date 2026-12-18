#ifndef DAG_USAGE_REDIRECTOR_HPP
#define DAG_USAGE_REDIRECTOR_HPP

#include <algorithm>
#include <variant>
#include <vector>
#include "value_objects/dag_usage.hpp"
#include "value_objects/expression.hpp"
#include "value_objects/node.hpp"
#include "value_objects/node_id.hpp"
#include "debug_assert.hpp"

// Points usages of nodes of shared syntax at another node of the same expression: each slot named takes the new node
// in place of the one it held. A parent keeps its ID and its other children; nothing is interned, so no parent merges
// into another. Every node left with no usage is then freed, with what only it used. Returns the nodes freed.
template<typename IEraseUsage, typename IInsertUsage, typename ITryFreeNode>
struct dag_usage_redirector {
    dag_usage_redirector(IEraseUsage& erase_usage, IInsertUsage& insert_usage, ITryFreeNode& try_free_node);
    std::vector<node_id> redirect_usages(expression& e, const std::vector<dag_usage>& usages, node_id to);
private:
    IEraseUsage& erase_usage_;
    IInsertUsage& insert_usage_;
    ITryFreeNode& try_free_node_;
};

#define DAG_USAGE_REDIRECTOR_TEMPLATE template<typename IEraseUsage, typename IInsertUsage, typename ITryFreeNode>
#define DAG_USAGE_REDIRECTOR dag_usage_redirector<IEraseUsage, IInsertUsage, ITryFreeNode>

DAG_USAGE_REDIRECTOR_TEMPLATE
DAG_USAGE_REDIRECTOR::dag_usage_redirector(IEraseUsage& erase_usage, IInsertUsage& insert_usage,
                                           ITryFreeNode& try_free_node)
    : erase_usage_(erase_usage)
    , insert_usage_(insert_usage)
    , try_free_node_(try_free_node) {}

// A node is skipped once it is freed: one left node's going can take another with it.
DAG_USAGE_REDIRECTOR_TEMPLATE
std::vector<node_id> DAG_USAGE_REDIRECTOR::redirect_usages(expression& e, const std::vector<dag_usage>& usages,
                                                           node_id to) {
    std::vector<node_id> left;
    for (const dag_usage& usage : usages) {
        node_id& slot = usage.parent.has_value()
                            ? std::get<node::call>(e.nodes.at(usage.parent.value()).content).children.at(usage.slot)
                            : e.roots.at(usage.slot);
        const node_id from = slot;
        DEBUG_ASSERT(from != to);
        erase_usage_.erase_usage(from, usage);
        slot = to;
        insert_usage_.insert_usage(to, usage);
        const bool listed = std::find(left.begin(), left.end(), from) != left.end();
        if (!listed) left.push_back(from);
    }
    std::vector<node_id> freed;
    for (const node_id from : left) {
        if (!e.nodes.contains(from)) continue;
        const std::vector<node_id> gone = try_free_node_.try_free_node(e, from);
        freed.insert(freed.end(), gone.begin(), gone.end());
    }
    return freed;
}

#undef DAG_USAGE_REDIRECTOR_TEMPLATE
#undef DAG_USAGE_REDIRECTOR

#endif
