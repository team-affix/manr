#ifndef STEP_CHARGER_HPP
#define STEP_CHARGER_HPP

#include <any>
#include <cstddef>
#include "value_objects/function_definition.hpp"
#include "value_objects/record.hpp"

// What one call of a definition costs. Only a law that adds or removes a call with no evaluation names it besides
// the charger.
inline constexpr size_t k_call_steps = 1;

// The callable of every definition: charges one step, then runs the callable it wraps. With no step left it throws an
// `evaluation_failure` instead. A step is one call of a definition, and this is the only place one is charged.
struct step_charger {
    step_charger(function_definition::callable_t charged);
    std::any operator()(record& owner, size_t& remaining_steps, const std::any* arguments) const;
private:
    function_definition::callable_t charged_;
};

#endif
