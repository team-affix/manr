#ifndef BOOLEAN_CHOICE_CALLABLE_HPP
#define BOOLEAN_CHOICE_CALLABLE_HPP

#include <cstddef>
#include "value_objects/bit_column.hpp"
#include "value_objects/columns.hpp"
#include "value_objects/evaluation.hpp"

// The callable of `mux`, its second argument where its first is true and its third where it is false, on every row at
// once, a word of 64 rows at a time.
struct boolean_choice_callable {
    bit_column operator()(record& owner, size_t& remaining_steps, const columns& arguments) const;
};

#endif
