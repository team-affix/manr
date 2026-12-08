#ifndef LIST_REVERSE_CALLABLE_HPP
#define LIST_REVERSE_CALLABLE_HPP

#include <any>
#include <cstddef>
#include "value_objects/evaluation.hpp"

// The callable of `reverse`: a list's integers in reverse order.
struct list_reverse_callable {
    std::any operator()(record& owner, size_t& remaining_steps, const std::any* arguments) const;
};

#endif
