#ifndef CALL_SYNTAX_INLINER_HPP
#define CALL_SYNTAX_INLINER_HPP

#include <cstddef>
#include <optional>
#include <variant>
#include <vector>
#include "infrastructure/body.hpp"
#include "value_objects/inlined_call.hpp"
#include "value_objects/node.hpp"
#include "value_objects/node_id.hpp"

// Inlines a call to a body in the caller's syntax: copies of the callee's nodes, with new IDs, take the call node's
// slot, each param replaced by its argument's node, and the arguments no param reads are erased. The callee is left
// as it is. Refuses, changing nothing, when the callee is a primitive, or when a param occurs more than once and its
// argument is not a param itself: a computation is never duplicated, a read of an argument can be.
template<typename IGetBody, typename IMakeNodeId>
struct call_syntax_inliner {
    call_syntax_inliner(IGetBody& get_body, IMakeNodeId& make_node_id);
    std::optional<inlined_call> try_inline_syntax(body& caller, node_id call_node);
private:
    node_id copy_node(const body& callee, body& caller, node_id id, const std::vector<node_id>& arguments,
                      std::vector<size_t>& reads, inlined_call& inlined);
    void erase_subtree(body& caller, node_id id, inlined_call& inlined);

    IGetBody& get_body_;
    IMakeNodeId& make_node_id_;
};

#define CALL_SYNTAX_INLINER_TEMPLATE template<typename IGetBody, typename IMakeNodeId>
#define CALL_SYNTAX_INLINER call_syntax_inliner<IGetBody, IMakeNodeId>

CALL_SYNTAX_INLINER_TEMPLATE
CALL_SYNTAX_INLINER::call_syntax_inliner(IGetBody& get_body, IMakeNodeId& make_node_id)
    : get_body_(get_body)
    , make_node_id_(make_node_id) {}

CALL_SYNTAX_INLINER_TEMPLATE
std::optional<inlined_call> CALL_SYNTAX_INLINER::try_inline_syntax(body& caller, node_id call_node) {
    const node::call call = std::get<node::call>(caller.get_node(call_node).content);
    const body* const callee = get_body_.get(call.definition.get());
    if (callee == nullptr) return std::nullopt;

    std::vector<size_t> reads(call.children.size(), 0);
    for (const auto& [id, read] : callee->get_nodes()) {
        const node::param* param = std::get_if<node::param>(&read.content);
        if (param != nullptr) ++reads[param->index];
    }
    for (size_t index = 0; index < reads.size(); ++index) {
        const bool argument_is_param =
            std::holds_alternative<node::param>(caller.get_node(call.children[index]).content);
        if (reads[index] > 1 && !argument_is_param) return std::nullopt;
    }

    inlined_call inlined{.copied = {}, .duplicated = {}, .unread = {}};
    std::vector<size_t> reads_left = reads;
    const node_id root = copy_node(*callee, caller, callee->get_root(), call.children, reads_left, inlined);
    caller.replace_node(call_node, root);
    caller.erase_node(call_node);
    for (size_t index = 0; index < reads.size(); ++index)
        if (reads[index] == 0) erase_subtree(caller, call.children[index], inlined);
    return inlined;
}

// Copies the callee's subtree at `id` into the caller and returns the node that stands for it there. `reads` counts,
// per param, the occurrences not copied yet: the last one copied uses the argument's node, the others a copy of it.
CALL_SYNTAX_INLINER_TEMPLATE
node_id CALL_SYNTAX_INLINER::copy_node(const body& callee, body& caller, node_id id,
                                       const std::vector<node_id>& arguments, std::vector<size_t>& reads,
                                       inlined_call& inlined) {
    const node& copied = callee.get_node(id);
    if (const node::param* param = std::get_if<node::param>(&copied.content)) {
        const node_id argument = arguments[param->index];
        --reads[param->index];
        if (reads[param->index] == 0) return argument;
        const node_id duplicate = make_node_id_.make_node_id();
        caller.insert_node(duplicate, caller.get_node(argument));
        inlined.duplicated.emplace_back(argument, duplicate);
        return duplicate;
    }

    const node_id copy = make_node_id_.make_node_id();
    inlined.copied.emplace_back(id, copy);
    const node::call* call = std::get_if<node::call>(&copied.content);
    if (call == nullptr) {
        caller.insert_node(copy, copied);
        return copy;
    }
    std::vector<node_id> children;
    children.reserve(call->children.size());
    for (const node_id child : call->children)
        children.push_back(copy_node(callee, caller, child, arguments, reads, inlined));
    caller.insert_node(copy,
                       node{.content = node::call{.definition = call->definition, .children = std::move(children)}});
    return copy;
}

CALL_SYNTAX_INLINER_TEMPLATE
void CALL_SYNTAX_INLINER::erase_subtree(body& caller, node_id id, inlined_call& inlined) {
    const node::call* call = std::get_if<node::call>(&caller.get_node(id).content);
    const std::vector<node_id> children = call == nullptr ? std::vector<node_id>() : call->children;
    caller.erase_node(id);
    inlined.unread.push_back(id);
    for (const node_id child : children)
        erase_subtree(caller, child, inlined);
}

#undef CALL_SYNTAX_INLINER_TEMPLATE
#undef CALL_SYNTAX_INLINER

#endif
