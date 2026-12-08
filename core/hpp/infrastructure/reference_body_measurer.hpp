#ifndef REFERENCE_BODY_MEASURER_HPP
#define REFERENCE_BODY_MEASURER_HPP

#include <cstddef>
#include "value_objects/function_definition.hpp"

// Measures a reference by the size it adds to a model: one node, plus its body's nodes when it has a body.
struct reference_body_measurer {
    size_t measure_reference(const function_definition& referenced) const;
};

#endif
