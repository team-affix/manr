#ifndef LIST_CONS_CALLABLE_HPP
#define LIST_CONS_CALLABLE_HPP

#include <any>
#include <cstddef>
#include "value_objects/evaluation.hpp"

// The callable of `cons`: a list with an integer put in front.
struct list_cons_callable {
    std::any operator()(record& owner, size_t& remaining_steps, const std::any* arguments) const;
};

#endif
