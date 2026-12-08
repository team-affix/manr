#ifndef TREE_VALUE_CALLABLE_HPP
#define TREE_VALUE_CALLABLE_HPP

#include <any>
#include <cstddef>
#include "value_objects/evaluation.hpp"

// The callable of `value`: a tree's root integer, or 0 for the empty tree (every primitive is total).
struct tree_value_callable {
    std::any operator()(record& owner, size_t& remaining_steps, const std::any* arguments) const;
};

#endif
