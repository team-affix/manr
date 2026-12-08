#ifndef INTEGER_MAX_CALLABLE_HPP
#define INTEGER_MAX_CALLABLE_HPP

#include <any>
#include <cstddef>
#include "value_objects/evaluation.hpp"

// The callable of `max`: the larger of two integers.
struct integer_max_callable {
    std::any operator()(record& owner, size_t& remaining_steps, const std::any* arguments) const;
};

#endif
