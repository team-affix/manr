#ifndef NODE_POOL_HPP
#define NODE_POOL_HPP

#include <cstddef>
#include <unordered_set>
#include "value_objects/node.hpp"
#include "infrastructure/node_hasher.hpp"

// Hash-conses nodes: structurally equal nodes share one address. This saves memory only; nothing may rely on it, and a
// pool that does not intern must give the same results. Addresses stay valid for the pool's lifetime.
struct node_pool {
    node_pool();
    const node* intern(node e);
    size_t size() const;
private:
    using set_t = std::unordered_set<node, node_hasher>;

    set_t nodes_;
};

#endif
