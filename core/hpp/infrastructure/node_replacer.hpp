#ifndef NODE_REPLACER_HPP
#define NODE_REPLACER_HPP

#include <unordered_map>
#include <variant>
#include <vector>
#include "value_objects/node.hpp"

// Replaces every occurrence of `target` in `e` with `replacement`, rebuilding the calls above each one through the
// injected intern. A subtree with no occurrence is returned as it is. Every occurrence of one node computes the same
// value in an activation, so a replacement valid at one is valid at all of them.
template<typename IInternNode>
struct node_replacer {
    node_replacer(IInternNode& intern_node);
    const node* replace(const node* e, const node* target, const node* replacement);
private:
    using memo_t = std::unordered_map<const node*, const node*>;

    const node* replace_node(const node* e, const node* target, const node* replacement, memo_t& memo);

    IInternNode& intern_node_;
};

#define NODE_REPLACER_TEMPLATE template<typename IInternNode>
#define NODE_REPLACER node_replacer<IInternNode>

NODE_REPLACER_TEMPLATE
NODE_REPLACER::node_replacer(IInternNode& intern_node)
    : intern_node_(intern_node) {}

NODE_REPLACER_TEMPLATE
const node* NODE_REPLACER::replace(const node* e, const node* target, const node* replacement) {
    memo_t memo;
    return replace_node(e, target, replacement, memo);
}

NODE_REPLACER_TEMPLATE
const node* NODE_REPLACER::replace_node(const node* e, const node* target, const node* replacement, memo_t& memo) {
    if (e == target) return replacement;
    const node::call* call = std::get_if<node::call>(&e->content);
    if (call == nullptr) return e;
    const auto done = memo.find(e);
    if (done != memo.end()) return done->second;

    std::vector<const node*> children;
    children.reserve(call->children.size());
    for (const node* child : call->children)
        children.push_back(replace_node(child, target, replacement, memo));
    const bool unchanged = children == call->children;
    const node* rebuilt = unchanged
        ? e
        : intern_node_.intern(node{.content = node::call{.definition = call->definition, .children = children}});
    memo.emplace(e, rebuilt);
    return rebuilt;
}

#undef NODE_REPLACER_TEMPLATE
#undef NODE_REPLACER

#endif
