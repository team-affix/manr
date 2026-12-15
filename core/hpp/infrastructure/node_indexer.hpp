#ifndef NODE_INDEXER_HPP
#define NODE_INDEXER_HPP

#include <variant>
#include "value_objects/expression.hpp"
#include "value_objects/node.hpp"
#include "value_objects/node_id.hpp"

// Lists a node just put in an expression the model reaches, the mirror image of the node unindexer: the node, and if it
// is a call, it as its children's parent; if it calls a helper, the call and one caller more for the helper. A helper
// reached for the first time has every node of its own listed the same way. A node of an expression the model does not
// reach is left out: it is listed when a call first reaches its expression. Recursive, one helper deeper at a time.
template<typename IGetCallers, typename ISetCallers, typename IInsertNode, typename ISetParent,
         typename IInsertCall>
struct node_indexer {
    node_indexer(IGetCallers& get_callers, ISetCallers& set_callers, IInsertNode& insert_node,
                 ISetParent& set_parent, IInsertCall& insert_call);
    void index_node(expression& e, node_id id);
private:
    void index_nodes(expression& e);

    IGetCallers& get_callers_;
    ISetCallers& set_callers_;
    IInsertNode& insert_node_;
    ISetParent& set_parent_;
    IInsertCall& insert_call_;
};

#define NODE_INDEXER_TEMPLATE \
    template<typename IGetCallers, typename ISetCallers, typename IInsertNode, typename ISetParent, \
             typename IInsertCall>
#define NODE_INDEXER node_indexer<IGetCallers, ISetCallers, IInsertNode, ISetParent, IInsertCall>

NODE_INDEXER_TEMPLATE
NODE_INDEXER::node_indexer(IGetCallers& get_callers, ISetCallers& set_callers, IInsertNode& insert_node,
                           ISetParent& set_parent, IInsertCall& insert_call)
    : get_callers_(get_callers)
    , set_callers_(set_callers)
    , insert_node_(insert_node)
    , set_parent_(set_parent)
    , insert_call_(insert_call) {}

NODE_INDEXER_TEMPLATE
void NODE_INDEXER::index_node(expression& e, node_id id) {
    if (get_callers_.get_callers(&e) == 0) return;
    insert_node_.insert_node(&e, id);
    const node::call* const call = std::get_if<node::call>(&e.nodes.at(id).content);
    if (call == nullptr) return;
    for (const node_id child : call->children)
        set_parent_.set_parent(child, id);
    if (call->definition->expression == nullptr) return;
    insert_call_.insert_call(&e, id);
    expression& callee = *call->definition->expression;
    const size_t callers = get_callers_.get_callers(&callee);
    set_callers_.set_callers(&callee, callers + 1, call->definition);
    if (callers == 0) index_nodes(callee);
}

// Lists every node of a helper gaining its first caller. Recursive, through index_node.
NODE_INDEXER_TEMPLATE
void NODE_INDEXER::index_nodes(expression& e) {
    for (const auto& [id, found] : e.nodes)
        index_node(e, id);
}

#undef NODE_INDEXER_TEMPLATE
#undef NODE_INDEXER

#endif
