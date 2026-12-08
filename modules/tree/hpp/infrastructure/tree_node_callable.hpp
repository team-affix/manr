#ifndef TREE_NODE_CALLABLE_HPP
#define TREE_NODE_CALLABLE_HPP

#include <any>
#include <cstddef>
#include "value_objects/evaluation.hpp"

// The callable of `node`: the tree with the given integer at its root and the given left and right subtrees.
struct tree_node_callable {
    std::any operator()(record& owner, size_t& remaining_steps, const std::any* arguments) const;
};

#endif
