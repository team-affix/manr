#ifndef INTEGER_DIVIDE_CALLABLE_HPP
#define INTEGER_DIVIDE_CALLABLE_HPP

#include <any>
#include <cstddef>
#include "value_objects/evaluation.hpp"

// The callable of `div`: the first integer divided by the second, rounded toward zero; 0 when the second is 0
// (every primitive is total).
struct integer_divide_callable {
    std::any operator()(record& owner, size_t& remaining_steps, const std::any* arguments) const;
};

#endif
