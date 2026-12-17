#ifndef DAG_NODE_INTERNER_HPP
#define DAG_NODE_INTERNER_HPP

#include <optional>
#include <utility>
#include <variant>
#include "value_objects/dag_usage.hpp"
#include "value_objects/expression.hpp"
#include "value_objects/node.hpp"
#include "value_objects/node_id.hpp"

// Interns a node into shared syntax: returns the node of the expression with that content, and whether it was made
// just now. A new node gets a new ID, is listed with its content, and is one usage more of each of its children, one
// per slot. A new node has no usage until someone points an edge at it.
template<typename IFindNode, typename IMakeId, typename IInsertContent, typename IInsertNode, typename IInsertUsage>
struct dag_node_interner {
    dag_node_interner(IFindNode& find_node, IMakeId& make_id, IInsertContent& insert_content,
                      IInsertNode& insert_node, IInsertUsage& insert_usage);
    std::pair<node_id, bool> intern_node(expression& e, const node& content);
private:
    IFindNode& find_node_;
    IMakeId& make_id_;
    IInsertContent& insert_content_;
    IInsertNode& insert_node_;
    IInsertUsage& insert_usage_;
};

#define DAG_NODE_INTERNER_TEMPLATE                                                                                   \
    template<typename IFindNode, typename IMakeId, typename IInsertContent, typename IInsertNode,                    \
             typename IInsertUsage>
#define DAG_NODE_INTERNER dag_node_interner<IFindNode, IMakeId, IInsertContent, IInsertNode, IInsertUsage>

DAG_NODE_INTERNER_TEMPLATE
DAG_NODE_INTERNER::dag_node_interner(IFindNode& find_node, IMakeId& make_id, IInsertContent& insert_content,
                                     IInsertNode& insert_node, IInsertUsage& insert_usage)
    : find_node_(find_node)
    , make_id_(make_id)
    , insert_content_(insert_content)
    , insert_node_(insert_node)
    , insert_usage_(insert_usage) {}

DAG_NODE_INTERNER_TEMPLATE
std::pair<node_id, bool> DAG_NODE_INTERNER::intern_node(expression& e, const node& content) {
    const std::optional<node_id> found = find_node_.find_node(&e, content);
    if (found.has_value()) return {found.value(), false};
    const node_id id = make_id_.make_id();
    e.nodes.emplace(id, content);
    insert_content_.insert_content(&e, content, id);
    insert_node_.insert_node(&e, id);
    const node::call* const call = std::get_if<node::call>(&content.content);
    if (call == nullptr) return {id, true};
    for (size_t slot = 0; slot < call->children.size(); ++slot)
        insert_usage_.insert_usage(call->children[slot], dag_usage{.parent = id, .slot = slot});
    return {id, true};
}

#undef DAG_NODE_INTERNER_TEMPLATE
#undef DAG_NODE_INTERNER

#endif
