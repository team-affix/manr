#ifndef FUNCTION_APPLIER_HPP
#define FUNCTION_APPLIER_HPP

#include <any>
#include <cstddef>
#include <vector>
#include "value_objects/evaluation.hpp"
#include "value_objects/function_value.hpp"

// Applies a function value to the rest of its arguments: runs its definition on the captured arguments followed by
// these. A higher-order primitive applies the functions it is given through this, passing on the record and the
// counter it was handed, so the steps and evaluations of the application belong to the primitive's own call.
struct function_applier {
    std::any apply_function(const function_value& applied, record& owner, size_t& remaining_steps,
                            const std::vector<std::any>& arguments) const;
};

#endif
