#ifndef STEP_CHARGER_HPP
#define STEP_CHARGER_HPP

#include <any>
#include <cstddef>
#include "value_objects/function_definition.hpp"
#include "value_objects/record.hpp"

// The callable of every definition: charges one step, then runs the callable it wraps. With no step left it throws an
// `evaluation_failure` instead. A step is one call of a definition, and this is the only place one is charged.
struct step_charger {
    step_charger(function_definition::callable_t charged);
    std::any operator()(record& owner, size_t& remaining_steps, const std::any* arguments) const;
private:
    function_definition::callable_t charged_;
};

#endif
