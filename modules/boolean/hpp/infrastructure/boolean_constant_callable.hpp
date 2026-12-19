#ifndef BOOLEAN_CONSTANT_CALLABLE_HPP
#define BOOLEAN_CONSTANT_CALLABLE_HPP

#include <cstddef>
#include "value_objects/bit_column.hpp"
#include "value_objects/columns.hpp"
#include "value_objects/evaluation.hpp"

// The callable of a constant, `true` or `false`: takes nothing and gives its bit on every row.
struct boolean_constant_callable {
    boolean_constant_callable(bool value);
    bit_column operator()(record& owner, size_t& remaining_steps, const columns& arguments) const;
private:
    bool value_;
};

#endif
