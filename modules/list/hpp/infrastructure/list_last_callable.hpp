#ifndef LIST_LAST_CALLABLE_HPP
#define LIST_LAST_CALLABLE_HPP

#include <any>
#include <cstddef>
#include "value_objects/evaluation.hpp"

// The callable of `last`: a list's last integer, or 0 for the empty list.
struct list_last_callable {
    std::any operator()(record& owner, size_t& remaining_steps, const std::any* arguments) const;
};

#endif
