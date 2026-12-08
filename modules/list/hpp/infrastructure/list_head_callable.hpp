#ifndef LIST_HEAD_CALLABLE_HPP
#define LIST_HEAD_CALLABLE_HPP

#include <any>
#include <cstddef>
#include "value_objects/evaluation.hpp"

// The callable of `head`: a list's first integer, or 0 for the empty list (every primitive is total).
struct list_head_callable {
    std::any operator()(record& owner, size_t& remaining_steps, const std::any* arguments) const;
};

#endif
