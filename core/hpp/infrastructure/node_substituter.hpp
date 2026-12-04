#ifndef NODE_SUBSTITUTER_HPP
#define NODE_SUBSTITUTER_HPP

#include <unordered_map>
#include <variant>
#include <vector>
#include "value_objects/node.hpp"
#include "debug_assert.hpp"

// Substitutes nodes for params: every param `i` in `e` becomes `replacements[i]`, and every call above one is rebuilt
// through the injected intern. The replacements themselves are not walked.
template<typename IInternNode>
struct node_substituter {
    node_substituter(IInternNode& intern_node);
    const node* substitute(const node* e, const std::vector<const node*>& replacements);
private:
    using memo_t = std::unordered_map<const node*, const node*>;

    const node* substitute_node(const node* e, const std::vector<const node*>& replacements, memo_t& memo);

    IInternNode& intern_node_;
};

#define NODE_SUBSTITUTER_TEMPLATE template<typename IInternNode>
#define NODE_SUBSTITUTER node_substituter<IInternNode>

NODE_SUBSTITUTER_TEMPLATE
NODE_SUBSTITUTER::node_substituter(IInternNode& intern_node)
    : intern_node_(intern_node) {}

NODE_SUBSTITUTER_TEMPLATE
const node* NODE_SUBSTITUTER::substitute(const node* e, const std::vector<const node*>& replacements) {
    memo_t memo;
    return substitute_node(e, replacements, memo);
}

NODE_SUBSTITUTER_TEMPLATE
const node* NODE_SUBSTITUTER::substitute_node(const node* e, const std::vector<const node*>& replacements,
                                              memo_t& memo) {
    const auto done = memo.find(e);
    if (done != memo.end()) return done->second;

    if (const node::param* param = std::get_if<node::param>(&e->content)) {
        DEBUG_ASSERT(param->index < replacements.size());
        memo.emplace(e, replacements[param->index]);
        return replacements[param->index];
    }

    const node::call& call = std::get<node::call>(e->content);
    std::vector<const node*> children;
    children.reserve(call.children.size());
    for (const node* child : call.children)
        children.push_back(substitute_node(child, replacements, memo));
    const node* rebuilt = intern_node_.intern(node{.content = node::call{.definition = call.definition,
                                                                         .children = std::move(children)}});
    memo.emplace(e, rebuilt);
    return rebuilt;
}

#undef NODE_SUBSTITUTER_TEMPLATE
#undef NODE_SUBSTITUTER

#endif
