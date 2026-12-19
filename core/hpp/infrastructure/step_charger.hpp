#ifndef STEP_CHARGER_HPP
#define STEP_CHARGER_HPP

#include <cstddef>
#include "value_objects/bit_column.hpp"
#include "value_objects/evaluation.hpp"
#include "value_objects/function_definition.hpp"

// What one call of a definition costs. Only a law that adds or removes a call with no evaluation names it besides
// the charger.
inline constexpr size_t k_call_steps = 1;

// The callable of every definition: charges one step to the record being computed and to the counter, on every row
// alike (each row has the counter's steps left), then runs the callable it wraps. With no step left it throws an
// `evaluation_failure` instead. A step is one call of a definition, and every call made by evaluation is charged here;
// only a law that puts a call in place with no evaluation (extracting a cut) writes its step itself.
struct step_charger {
    step_charger(function_definition::callable_t wrapped);
    bit_column operator()(record& owner, size_t& remaining_steps, const columns& arguments) const;
private:
    function_definition::callable_t wrapped_;
};

#endif
