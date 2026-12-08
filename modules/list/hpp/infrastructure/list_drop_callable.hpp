#ifndef LIST_DROP_CALLABLE_HPP
#define LIST_DROP_CALLABLE_HPP

#include <any>
#include <cstddef>
#include "value_objects/evaluation.hpp"

// The callable of `drop`: a list without its first n integers, none dropped when n is not positive.
struct list_drop_callable {
    std::any operator()(record& owner, size_t& remaining_steps, const std::any* arguments) const;
};

#endif
