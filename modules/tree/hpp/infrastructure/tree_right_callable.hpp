#ifndef TREE_RIGHT_CALLABLE_HPP
#define TREE_RIGHT_CALLABLE_HPP

#include <any>
#include <cstddef>
#include "value_objects/evaluation.hpp"

// The callable of `right`: a tree's right subtree, or the empty tree for the empty tree (every primitive is total).
struct tree_right_callable {
    std::any operator()(record& owner, size_t& remaining_steps, const std::any* arguments) const;
};

#endif
