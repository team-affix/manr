#ifndef LIST_MINIMUM_CALLABLE_HPP
#define LIST_MINIMUM_CALLABLE_HPP

#include <any>
#include <cstddef>
#include "value_objects/evaluation.hpp"

// The callable of `minimum`: a list's smallest integer, or 0 for the empty list.
struct list_minimum_callable {
    std::any operator()(record& owner, size_t& remaining_steps, const std::any* arguments) const;
};

#endif
