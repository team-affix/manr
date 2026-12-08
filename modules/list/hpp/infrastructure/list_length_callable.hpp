#ifndef LIST_LENGTH_CALLABLE_HPP
#define LIST_LENGTH_CALLABLE_HPP

#include <any>
#include <cstddef>
#include "value_objects/evaluation.hpp"

// The callable of `length`: how many integers a list holds.
struct list_length_callable {
    std::any operator()(record& owner, size_t& remaining_steps, const std::any* arguments) const;
};

#endif
