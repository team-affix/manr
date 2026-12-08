#ifndef LIST_MAXIMUM_CALLABLE_HPP
#define LIST_MAXIMUM_CALLABLE_HPP

#include <any>
#include <cstddef>
#include "value_objects/evaluation.hpp"

// The callable of `maximum`: a list's largest integer, or 0 for the empty list.
struct list_maximum_callable {
    std::any operator()(record& owner, size_t& remaining_steps, const std::any* arguments) const;
};

#endif
