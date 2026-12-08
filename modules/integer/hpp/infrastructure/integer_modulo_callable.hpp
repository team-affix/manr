#ifndef INTEGER_MODULO_CALLABLE_HPP
#define INTEGER_MODULO_CALLABLE_HPP

#include <any>
#include <cstddef>
#include "value_objects/evaluation.hpp"

// The callable of `mod`: the remainder of the first integer divided by the second, with the sign of the first;
// the first itself when the second is 0 (every primitive is total).
struct integer_modulo_callable {
    std::any operator()(record& owner, size_t& remaining_steps, const std::any* arguments) const;
};

#endif
