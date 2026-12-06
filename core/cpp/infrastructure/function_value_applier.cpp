#include "infrastructure/function_value_applier.hpp"

std::any function_value_applier::apply_function_value(const function_value& applied, record& owner,
                                                      size_t& remaining_steps,
                                                      const std::vector<std::any>& arguments) const {
    std::vector<std::any> values = applied.captured;
    values.insert(values.end(), arguments.begin(), arguments.end());
    return applied.definition->callable(owner, remaining_steps, values.data());
}
