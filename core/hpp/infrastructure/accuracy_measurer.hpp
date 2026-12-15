#ifndef ACCURACY_MEASURER_HPP
#define ACCURACY_MEASURER_HPP

#include <vector>
#include "value_objects/accuracy.hpp"
#include "value_objects/function_definition.hpp"
#include "value_objects/sample.hpp"

// Measures how general a model is: the share of output bits it gives right on samples, which may be samples it never
// saw, and the share of samples it gives wholly right. Runs the model with no step budget and keeps nothing. No
// samples count as all right.
struct accuracy_measurer {
    accuracy measure_accuracy(const function_definition& model, const std::vector<sample>& samples) const;
};

#endif
