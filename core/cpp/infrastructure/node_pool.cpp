#include "infrastructure/node_pool.hpp"

#include <utility>

node_pool::node_pool()
    : nodes_() {}

const node* node_pool::intern(node e) {
    return &*nodes_.insert(std::move(e)).first;
}

size_t node_pool::size() const {
    return nodes_.size();
}
