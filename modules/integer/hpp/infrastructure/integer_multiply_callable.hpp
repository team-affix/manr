#ifndef INTEGER_MULTIPLY_CALLABLE_HPP
#define INTEGER_MULTIPLY_CALLABLE_HPP

#include <any>
#include <cstddef>
#include "value_objects/evaluation.hpp"

// The callable of `multiply`: the product of two integers.
struct integer_multiply_callable {
    std::any operator()(record& owner, size_t& remaining_steps, const std::any* arguments) const;
};

#endif
