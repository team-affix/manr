#ifndef BOOLEAN_XOR_CALLABLE_HPP
#define BOOLEAN_XOR_CALLABLE_HPP

#include <cstddef>
#include "value_objects/bit_column.hpp"
#include "value_objects/columns.hpp"
#include "value_objects/evaluation.hpp"

// The callable of `xor`, on every row at once, a word of 64 rows at a time.
struct boolean_xor_callable {
    bit_column operator()(record& owner, size_t& remaining_steps, const columns& arguments) const;
};

#endif
