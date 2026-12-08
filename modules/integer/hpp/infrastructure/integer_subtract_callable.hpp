#ifndef INTEGER_SUBTRACT_CALLABLE_HPP
#define INTEGER_SUBTRACT_CALLABLE_HPP

#include <any>
#include <cstddef>
#include "value_objects/evaluation.hpp"

// The callable of `subtract`: the first integer minus the second.
struct integer_subtract_callable {
    std::any operator()(record& owner, size_t& remaining_steps, const std::any* arguments) const;
};

#endif
