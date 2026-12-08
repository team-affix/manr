#ifndef INTEGER_EQUAL_CALLABLE_HPP
#define INTEGER_EQUAL_CALLABLE_HPP

#include <any>
#include <cstddef>
#include "value_objects/evaluation.hpp"

// The callable of `equal`: whether two integers are equal.
struct integer_equal_callable {
    std::any operator()(record& owner, size_t& remaining_steps, const std::any* arguments) const;
};

#endif
