#include "infrastructure/step_charger.hpp"

#include <utility>
#include "value_objects/evaluation_failure.hpp"

step_charger::step_charger(function_definition::callable_t charged)
    : charged_(std::move(charged)) {}

std::any step_charger::operator()(record& owner, size_t& remaining_steps, const std::any* arguments) const {
    if (remaining_steps < k_call_steps)
        throw evaluation_failure{.reason = evaluation_failure::reason_t::step_budget_exhausted};
    remaining_steps -= k_call_steps;
    return charged_(owner, remaining_steps, arguments);
}
