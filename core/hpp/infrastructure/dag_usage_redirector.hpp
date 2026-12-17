#ifndef DAG_USAGE_REDIRECTOR_HPP
#define DAG_USAGE_REDIRECTOR_HPP

#include <algorithm>
#include <optional>
#include <set>
#include <variant>
#include <vector>
#include "value_objects/dag_usage.hpp"
#include "value_objects/expression.hpp"
#include "value_objects/node.hpp"
#include "value_objects/node_id.hpp"
#include "debug_assert.hpp"

// Points usages of nodes of shared syntax at another node of the same expression, keeping every node's content its
// own. A parent whose child changed has new content: if no node has it, the parent keeps its ID under it; if another
// node has it, every usage of the parent is pointed at that node in turn, which can repeat upwards and stops because
// each time a node goes. Every node left with no usage is then freed, with what only it used. Returns the nodes freed.
template<typename IGetUsages, typename IEraseUsage, typename IInsertUsage, typename IFindNode,
         typename IInsertContent, typename IEraseContent, typename ITryFreeNode>
struct dag_usage_redirector {
    dag_usage_redirector(IGetUsages& get_usages, IEraseUsage& erase_usage, IInsertUsage& insert_usage,
                         IFindNode& find_node, IInsertContent& insert_content, IEraseContent& erase_content,
                         ITryFreeNode& try_free_node);
    std::vector<node_id> redirect_usages(expression& e, const std::vector<dag_usage>& usages, node_id to);
private:
    void visit_usages(expression& e, const std::vector<dag_usage>& usages, node_id to, std::vector<node_id>& freed);
    IGetUsages& get_usages_;
    IEraseUsage& erase_usage_;
    IInsertUsage& insert_usage_;
    IFindNode& find_node_;
    IInsertContent& insert_content_;
    IEraseContent& erase_content_;
    ITryFreeNode& try_free_node_;
};

#define DAG_USAGE_REDIRECTOR_TEMPLATE                                                                                \
    template<typename IGetUsages, typename IEraseUsage, typename IInsertUsage, typename IFindNode,                   \
             typename IInsertContent, typename IEraseContent, typename ITryFreeNode>
#define DAG_USAGE_REDIRECTOR                                                                                         \
    dag_usage_redirector<IGetUsages, IEraseUsage, IInsertUsage, IFindNode, IInsertContent, IEraseContent,            \
                         ITryFreeNode>

DAG_USAGE_REDIRECTOR_TEMPLATE
DAG_USAGE_REDIRECTOR::dag_usage_redirector(IGetUsages& get_usages, IEraseUsage& erase_usage,
                                           IInsertUsage& insert_usage, IFindNode& find_node,
                                           IInsertContent& insert_content, IEraseContent& erase_content,
                                           ITryFreeNode& try_free_node)
    : get_usages_(get_usages)
    , erase_usage_(erase_usage)
    , insert_usage_(insert_usage)
    , find_node_(find_node)
    , insert_content_(insert_content)
    , erase_content_(erase_content)
    , try_free_node_(try_free_node) {}

DAG_USAGE_REDIRECTOR_TEMPLATE
std::vector<node_id> DAG_USAGE_REDIRECTOR::redirect_usages(expression& e, const std::vector<dag_usage>& usages,
                                                           node_id to) {
    std::vector<node_id> freed;
    visit_usages(e, usages, to, freed);
    return freed;
}

// The changed parents forget their content before any slot changes, so that none is found under its old content; a
// parent a merge further down changes again has forgotten it already, and is interned by the deeper call, so it is
// skipped here once it holds its content again. A node is skipped once it is freed: a merged parent's going can take
// another changed parent, or the node the usages left, with it. Recursive, once for each merge.
DAG_USAGE_REDIRECTOR_TEMPLATE
void DAG_USAGE_REDIRECTOR::visit_usages(expression& e, const std::vector<dag_usage>& usages, node_id to,
                                        std::vector<node_id>& freed) {
    std::vector<node_id> parents;
    for (const dag_usage& usage : usages) {
        if (!usage.parent.has_value()) continue;
        const node_id parent = usage.parent.value();
        const bool listed = std::find(parents.begin(), parents.end(), parent) != parents.end();
        if (listed) continue;
        parents.push_back(parent);
        const bool holds_content = find_node_.find_node(&e, e.nodes.at(parent)) == std::optional<node_id>(parent);
        if (holds_content) erase_content_.erase_content(&e, e.nodes.at(parent));
    }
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
    for (const node_id parent : parents) {
        if (!e.nodes.contains(parent)) continue;
        const std::optional<node_id> existing = find_node_.find_node(&e, e.nodes.at(parent));
        if (!existing.has_value()) {
            insert_content_.insert_content(&e, e.nodes.at(parent), parent);
            continue;
        }
        const bool interned_already = existing.value() == parent;
        if (interned_already) continue;
        const std::set<dag_usage>& merged = get_usages_.get_usages(parent);
        visit_usages(e, std::vector<dag_usage>(merged.begin(), merged.end()), existing.value(), freed);
    }
    for (const node_id from : left) {
        if (!e.nodes.contains(from)) continue;
        const std::vector<node_id> gone = try_free_node_.try_free_node(e, from);
        freed.insert(freed.end(), gone.begin(), gone.end());
    }
}

#undef DAG_USAGE_REDIRECTOR_TEMPLATE
#undef DAG_USAGE_REDIRECTOR

#endif
