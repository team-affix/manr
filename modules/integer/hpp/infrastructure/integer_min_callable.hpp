#ifndef INTEGER_MIN_CALLABLE_HPP
#define INTEGER_MIN_CALLABLE_HPP

#include <any>
#include <cstddef>
#include "value_objects/evaluation.hpp"

// The callable of `min`: the smaller of two integers.
struct integer_min_callable {
    std::any operator()(record& owner, size_t& remaining_steps, const std::any* arguments) const;
};

#endif
