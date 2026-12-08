#ifndef INTEGER_PAIR_CALLABLE_HPP
#define INTEGER_PAIR_CALLABLE_HPP

#include <any>
#include <cstddef>
#include "value_objects/evaluation.hpp"

// The callable of `pair`: the pair of two integers.
struct integer_pair_callable {
    std::any operator()(record& owner, size_t& remaining_steps, const std::any* arguments) const;
};

#endif
