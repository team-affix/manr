#ifndef INTEGER_SECOND_CALLABLE_HPP
#define INTEGER_SECOND_CALLABLE_HPP

#include <any>
#include <cstddef>
#include "value_objects/evaluation.hpp"

// The callable of `second`: a pair's second integer.
struct integer_second_callable {
    std::any operator()(record& owner, size_t& remaining_steps, const std::any* arguments) const;
};

#endif
