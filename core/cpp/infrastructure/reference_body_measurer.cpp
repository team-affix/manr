#include "infrastructure/reference_body_measurer.hpp"

#include "value_objects/expression.hpp"

size_t reference_body_measurer::measure_reference(const function_definition& referenced) const {
    return 1 + (referenced.expression == nullptr ? 0 : referenced.expression->nodes.size());
}
