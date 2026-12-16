#ifndef BOOLEAN_XOR_CALLABLE_HPP
#define BOOLEAN_XOR_CALLABLE_HPP

#include <cstddef>
#include <vector>
#include "value_objects/columns.hpp"
#include "value_objects/evaluation.hpp"

// The callable of `xor`, on every row at once.
struct boolean_xor_callable {
    std::vector<bool> operator()(record& owner, size_t& remaining_steps, const columns& arguments) const;
};

#endif
