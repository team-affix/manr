#ifndef INTEGER_NEGATE_CALLABLE_HPP
#define INTEGER_NEGATE_CALLABLE_HPP

#include <any>
#include <cstddef>
#include "value_objects/evaluation.hpp"

// The callable of `negate`: an integer's negation.
struct integer_negate_callable {
    std::any operator()(record& owner, size_t& remaining_steps, const std::any* arguments) const;
};

#endif
