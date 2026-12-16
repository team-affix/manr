#include "infrastructure/step_charger.hpp"

#include <utility>
#include "value_objects/evaluation_failure.hpp"

step_charger::step_charger(function_definition::callable_t wrapped)
    : wrapped_(std::move(wrapped)) {}

std::vector<bool> step_charger::operator()(record& owner, size_t& remaining_steps, const columns& arguments) const {
    if (remaining_steps < k_call_steps)
        throw evaluation_failure{.reason = evaluation_failure::reason_t::step_budget_exhausted};
    remaining_steps -= k_call_steps;
    owner.steps += k_call_steps;
    return wrapped_(owner, remaining_steps, arguments);
}
