#ifndef INTEGER_LESS_CALLABLE_HPP
#define INTEGER_LESS_CALLABLE_HPP

#include <any>
#include <cstddef>
#include "value_objects/evaluation.hpp"

// The callable of `less`: whether the first integer is below the second.
struct integer_less_callable {
    std::any operator()(record& owner, size_t& remaining_steps, const std::any* arguments) const;
};

#endif
