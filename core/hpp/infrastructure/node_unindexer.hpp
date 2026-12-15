#ifndef NODE_UNINDEXER_HPP
#define NODE_UNINDEXER_HPP

#include <variant>
#include "value_objects/expression.hpp"
#include "value_objects/node.hpp"
#include "value_objects/node_id.hpp"

// Unlists a node about to leave an expression the model reaches, the mirror image of the node indexer: if it calls a
// helper, one caller fewer for the helper and the call, then the node. A helper left with no callers has every node of
// its own unlisted the same way first. The node's parent goes with it (its children, still in the expression, keep
// theirs until they leave too). A node of an expression the model does not reach was never listed. Recursive, one
// helper deeper at a time.
template<typename IGetCallers, typename ISetCallers, typename IEraseNode, typename IEraseCall,
         typename IEraseParent>
struct node_unindexer {
    node_unindexer(IGetCallers& get_callers, ISetCallers& set_callers, IEraseNode& erase_node,
                   IEraseCall& erase_call, IEraseParent& erase_parent);
    void unindex_node(expression& e, node_id id);
private:
    void unindex_nodes(expression& e);

    IGetCallers& get_callers_;
    ISetCallers& set_callers_;
    IEraseNode& erase_node_;
    IEraseCall& erase_call_;
    IEraseParent& erase_parent_;
};

#define NODE_UNINDEXER_TEMPLATE \
    template<typename IGetCallers, typename ISetCallers, typename IEraseNode, typename IEraseCall, \
             typename IEraseParent>
#define NODE_UNINDEXER node_unindexer<IGetCallers, ISetCallers, IEraseNode, IEraseCall, IEraseParent>

NODE_UNINDEXER_TEMPLATE
NODE_UNINDEXER::node_unindexer(IGetCallers& get_callers, ISetCallers& set_callers, IEraseNode& erase_node,
                               IEraseCall& erase_call, IEraseParent& erase_parent)
    : get_callers_(get_callers)
    , set_callers_(set_callers)
    , erase_node_(erase_node)
    , erase_call_(erase_call)
    , erase_parent_(erase_parent) {}

NODE_UNINDEXER_TEMPLATE
void NODE_UNINDEXER::unindex_node(expression& e, node_id id) {
    if (get_callers_.get_callers(&e) == 0) return;
    const node::call* const call = std::get_if<node::call>(&e.nodes.at(id).content);
    const bool calls_helper = call != nullptr && call->definition->expression != nullptr;
    if (!calls_helper) {
        erase_parent_.erase_parent(id);
        erase_node_.erase_node(id);
        return;
    }
    expression& callee = *call->definition->expression;
    const size_t callers = get_callers_.get_callers(&callee);
    if (callers == 1) unindex_nodes(callee);
    set_callers_.set_callers(&callee, callers - 1, call->definition);
    erase_call_.erase_call(id);
    erase_parent_.erase_parent(id);
    erase_node_.erase_node(id);
}

// Unlists every node of a helper losing its last caller. Recursive, through unindex_node.
NODE_UNINDEXER_TEMPLATE
void NODE_UNINDEXER::unindex_nodes(expression& e) {
    for (const auto& [id, found] : e.nodes)
        unindex_node(e, id);
}

#undef NODE_UNINDEXER_TEMPLATE
#undef NODE_UNINDEXER

#endif
