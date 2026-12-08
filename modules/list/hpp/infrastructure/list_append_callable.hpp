#ifndef LIST_APPEND_CALLABLE_HPP
#define LIST_APPEND_CALLABLE_HPP

#include <any>
#include <cstddef>
#include "value_objects/evaluation.hpp"

// The callable of `append`: one list followed by another.
struct list_append_callable {
    std::any operator()(record& owner, size_t& remaining_steps, const std::any* arguments) const;
};

#endif
