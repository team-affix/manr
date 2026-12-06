#include "infrastructure/body.hpp"

#include <algorithm>
#include <utility>
#include <variant>
#include "debug_assert.hpp"

body::body(std::vector<const type*> parameter_types)
    : parameter_types_(std::move(parameter_types))
    , root_(std::nullopt)
    , nodes_()
    , parents_() {}

const std::vector<const type*>& body::get_parameter_types() const {
    return parameter_types_;
}

node_id body::get_root() const {
    return root_.value();
}

void body::set_root(node_id root) {
    DEBUG_ASSERT(nodes_.contains(root));
    root_ = root;
    parents_.erase(root);
}

const node& body::get_node(node_id id) const {
    return nodes_.at(id);
}

const std::unordered_map<node_id, node>& body::get_nodes() const {
    return nodes_;
}

void body::insert_node(node_id id, node inserted) {
    DEBUG_ASSERT(!nodes_.contains(id));
    const node& kept = nodes_.emplace(id, std::move(inserted)).first->second;
    const node::call* call = std::get_if<node::call>(&kept.content);
    if (call == nullptr) return;
    for (const node_id child : call->children)
        parents_[child] = id;
}

void body::erase_node(node_id id) {
    const auto found = nodes_.find(id);
    DEBUG_ASSERT(found != nodes_.end());
    const node::call* call = std::get_if<node::call>(&found->second.content);
    const std::vector<node_id> children = call == nullptr ? std::vector<node_id>() : call->children;
    for (const node_id child : children) {
        const auto parent = parents_.find(child);
        const bool still_its_child = parent != parents_.end() && parent->second == id;
        if (still_its_child) parents_.erase(parent);
    }
    parents_.erase(id);
    nodes_.erase(found);
}

void body::replace_node(node_id replaced, node_id replacement) {
    DEBUG_ASSERT(nodes_.contains(replacement));
    const auto parent = parents_.find(replaced);
    if (parent == parents_.end()) {
        DEBUG_ASSERT(root_.has_value() && root_.value() == replaced);
        root_ = replacement;
        parents_.erase(replacement);
        return;
    }
    const node_id parent_id = parent->second;
    node::call& call = std::get<node::call>(nodes_.at(parent_id).content);
    std::replace(call.children.begin(), call.children.end(), replaced, replacement);
    parents_.erase(parent);
    parents_[replacement] = parent_id;
}
