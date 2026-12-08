#ifndef BOOLEAN_XOR_CALLABLE_HPP
#define BOOLEAN_XOR_CALLABLE_HPP

#include <any>
#include <cstddef>
#include "value_objects/evaluation.hpp"

// The callable of `xor`.
struct boolean_xor_callable {
    std::any operator()(record& owner, size_t& remaining_steps, const std::any* arguments) const;
};

#endif
