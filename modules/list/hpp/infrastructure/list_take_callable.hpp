#ifndef LIST_TAKE_CALLABLE_HPP
#define LIST_TAKE_CALLABLE_HPP

#include <any>
#include <cstddef>
#include "value_objects/evaluation.hpp"

// The callable of `take`: a list's first n integers, all of them when n exceeds its length, none when n is not
// positive.
struct list_take_callable {
    std::any operator()(record& owner, size_t& remaining_steps, const std::any* arguments) const;
};

#endif
