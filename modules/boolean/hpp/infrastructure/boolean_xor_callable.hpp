#ifndef BOOLEAN_XOR_CALLABLE_HPP
#define BOOLEAN_XOR_CALLABLE_HPP

#include <cstddef>
#include <vector>
#include "value_objects/evaluation.hpp"

// The callable of `xor`.
struct boolean_xor_callable {
    bool operator()(record& owner, size_t& remaining_steps, const std::vector<bool>& arguments) const;
};

#endif
