#ifndef SYNTAX_INLINER_HPP
#define SYNTAX_INLINER_HPP

#include <cstddef>
#include <optional>
#include <variant>
#include <vector>
#include "value_objects/expression.hpp"
#include "value_objects/function_definition.hpp"
#include "value_objects/inlined_call.hpp"
#include "value_objects/node.hpp"
#include "value_objects/node_id.hpp"

// Inlines a call in the caller's syntax: copies of the callee's nodes, with new IDs, take the call node's slot, each
// param replaced by its argument's node, and the arguments no param reads are erased. The callee is left as it is.
// Refuses, changing nothing, when the callee is a primitive, or when a param occurs more than once and its argument
// is not a param itself: a computation is never duplicated, a read of an argument can be. Every node put in is
// indexed, then every node taken out unindexed, so what the model reaches stays known without walking it; what is
// written, and the nodes above it, are warmed.
template<typename IMakeId, typename IReplaceNode, typename IIndexNode, typename IUnindexNode,
         typename IWarmNeighbourhood>
struct syntax_inliner {
    syntax_inliner(IMakeId& make_id, IReplaceNode& replace_node, IIndexNode& index_node,
                   IUnindexNode& unindex_node, IWarmNeighbourhood& warm_neighbourhood);
    std::optional<inlined_call> try_inline_syntax(expression& caller, node_id call_node);
private:
    node_id copy_node(const expression& callee, expression& caller, node_id id, const std::vector<node_id>& arguments,
                      std::vector<size_t>& reads, inlined_call& inlined);
    void erase_subtree(expression& caller, node_id id, inlined_call& inlined);

    IMakeId& make_id_;
    IReplaceNode& replace_node_;
    IIndexNode& index_node_;
    IUnindexNode& unindex_node_;
    IWarmNeighbourhood& warm_neighbourhood_;
};

#define SYNTAX_INLINER_TEMPLATE \
    template<typename IMakeId, typename IReplaceNode, typename IIndexNode, typename IUnindexNode, \
             typename IWarmNeighbourhood>
#define SYNTAX_INLINER syntax_inliner<IMakeId, IReplaceNode, IIndexNode, IUnindexNode, IWarmNeighbourhood>

SYNTAX_INLINER_TEMPLATE
SYNTAX_INLINER::syntax_inliner(IMakeId& make_id, IReplaceNode& replace_node, IIndexNode& index_node,
                               IUnindexNode& unindex_node, IWarmNeighbourhood& warm_neighbourhood)
    : make_id_(make_id)
    , replace_node_(replace_node)
    , index_node_(index_node)
    , unindex_node_(unindex_node)
    , warm_neighbourhood_(warm_neighbourhood) {}

SYNTAX_INLINER_TEMPLATE
std::optional<inlined_call> SYNTAX_INLINER::try_inline_syntax(expression& caller, node_id call_node) {
    const node::call call = std::get<node::call>(caller.nodes.at(call_node).content);
    const expression* const callee = call.definition->expression.get();
    if (callee == nullptr) return std::nullopt;
    std::vector<size_t> reads(call.children.size(), 0);
    for (const auto& [id, read] : callee->nodes) {
        const node::param* param = std::get_if<node::param>(&read.content);
        if (param != nullptr) ++reads[param->index];
    }
    for (size_t index = 0; index < reads.size(); ++index) {
        const node& argument = caller.nodes.at(call.children[index]);
        const bool argument_is_param = std::holds_alternative<node::param>(argument.content);
        if (reads[index] > 1 && !argument_is_param) return std::nullopt;
    }
    inlined_call inlined{.copied = {}, .duplicated = {}, .erased = {}};
    std::vector<size_t> reads_left = reads;
    const node_id root = copy_node(*callee, caller, callee->roots.front(), call.children, reads_left, inlined);
    replace_node_.replace_node(caller, call_node, root);
    warm_neighbourhood_.warm_neighbourhood(caller, root);
    unindex_node_.unindex_node(caller, call_node);
    caller.nodes.erase(call_node);
    for (size_t index = 0; index < reads.size(); ++index)
        if (reads[index] == 0) erase_subtree(caller, call.children[index], inlined);
    return inlined;
}

// Copies the callee's subtree at `id` into the caller and returns the node that stands for it there. `reads` counts,
// per param, the occurrences not copied yet: the last one copied uses the argument's node, the others a copy of it.
SYNTAX_INLINER_TEMPLATE
node_id SYNTAX_INLINER::copy_node(const expression& callee, expression& caller, node_id id,
                                  const std::vector<node_id>& arguments, std::vector<size_t>& reads,
                                  inlined_call& inlined) {
    const node& copied = callee.nodes.at(id);
    if (const node::param* param = std::get_if<node::param>(&copied.content)) {
        const node_id argument = arguments[param->index];
        --reads[param->index];
        if (reads[param->index] == 0) return argument;
        const node_id duplicate = make_id_.make_id();
        caller.nodes.emplace(duplicate, caller.nodes.at(argument));
        index_node_.index_node(caller, duplicate);
        inlined.duplicated.emplace_back(argument, duplicate);
        return duplicate;
    }
    const node_id copy = make_id_.make_id();
    inlined.copied.emplace_back(id, copy);
    const node::call* call = std::get_if<node::call>(&copied.content);
    if (call == nullptr) {
        caller.nodes.emplace(copy, copied);
        index_node_.index_node(caller, copy);
        return copy;
    }
    std::vector<node_id> children;
    children.reserve(call->children.size());
    for (const node_id child : call->children)
        children.push_back(copy_node(callee, caller, child, arguments, reads, inlined));
    caller.nodes.emplace(copy,
                         node{.content = node::call{.definition = call->definition, .children = std::move(children)}});
    index_node_.index_node(caller, copy);
    return copy;
}

SYNTAX_INLINER_TEMPLATE
void SYNTAX_INLINER::erase_subtree(expression& caller, node_id id, inlined_call& inlined) {
    const node::call* call = std::get_if<node::call>(&caller.nodes.at(id).content);
    const std::vector<node_id> children = call == nullptr ? std::vector<node_id>() : call->children;
    unindex_node_.unindex_node(caller, id);
    caller.nodes.erase(id);
    inlined.erased.push_back(id);
    for (const node_id child : children)
        erase_subtree(caller, child, inlined);
}

#undef SYNTAX_INLINER_TEMPLATE
#undef SYNTAX_INLINER

#endif
