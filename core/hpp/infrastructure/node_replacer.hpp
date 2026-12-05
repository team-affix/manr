#ifndef NODE_REPLACER_HPP
#define NODE_REPLACER_HPP

#include <memory>
#include <variant>
#include <vector>
#include "value_objects/node.hpp"
#include "value_objects/node_position.hpp"
#include "debug_assert.hpp"

// Replaces the node at one position under `e` with `replacement`, rebuilding only the calls on the path down to it
// through the injected intern. Every other occurrence of that node, and everything off the path, is left as it is.
template<typename IInternNode>
struct node_replacer {
    node_replacer(IInternNode& intern_node);
    const node* replace(const node* e, const std::shared_ptr<const node_position>& at, const node* replacement);
private:
    const node* replace_from(const node* e, const std::vector<size_t>& indices, size_t depth,
                             const node* replacement);

    IInternNode& intern_node_;
};

#define NODE_REPLACER_TEMPLATE template<typename IInternNode>
#define NODE_REPLACER node_replacer<IInternNode>

NODE_REPLACER_TEMPLATE
NODE_REPLACER::node_replacer(IInternNode& intern_node)
    : intern_node_(intern_node) {}

NODE_REPLACER_TEMPLATE
const node* NODE_REPLACER::replace(const node* e, const std::shared_ptr<const node_position>& at,
                                   const node* replacement) {
    std::vector<size_t> indices;
    for (const node_position* step = at.get(); step != nullptr; step = step->parent.get())
        indices.push_back(step->child_index);
    return replace_from(e, std::vector<size_t>(indices.rbegin(), indices.rend()), 0, replacement);
}

NODE_REPLACER_TEMPLATE
const node* NODE_REPLACER::replace_from(const node* e, const std::vector<size_t>& indices, size_t depth,
                                        const node* replacement) {
    if (depth == indices.size()) return replacement;
    const node::call* call = std::get_if<node::call>(&e->content);
    const size_t step = indices[depth];
    DEBUG_ASSERT(call != nullptr && step < call->children.size());

    std::vector<const node*> children = call->children;
    children[step] = replace_from(children[step], indices, depth + 1, replacement);
    return intern_node_.intern(node{.content = node::call{.definition = call->definition, .children = children}});
}

#undef NODE_REPLACER_TEMPLATE
#undef NODE_REPLACER

#endif
