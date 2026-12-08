#ifndef LIST_TAIL_CALLABLE_HPP
#define LIST_TAIL_CALLABLE_HPP

#include <any>
#include <cstddef>
#include "value_objects/evaluation.hpp"

// The callable of `tail`: a list without its first integer; the empty list stays empty.
struct list_tail_callable {
    std::any operator()(record& owner, size_t& remaining_steps, const std::any* arguments) const;
};

#endif
