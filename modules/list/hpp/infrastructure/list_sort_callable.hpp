#ifndef LIST_SORT_CALLABLE_HPP
#define LIST_SORT_CALLABLE_HPP

#include <any>
#include <cstddef>
#include "value_objects/evaluation.hpp"

// The callable of `sort`: a list's integers in ascending order.
struct list_sort_callable {
    std::any operator()(record& owner, size_t& remaining_steps, const std::any* arguments) const;
};

#endif
