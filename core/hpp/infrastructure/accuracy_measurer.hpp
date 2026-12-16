#ifndef ACCURACY_MEASURER_HPP
#define ACCURACY_MEASURER_HPP

#include <cstddef>
#include <limits>
#include <vector>
#include "value_objects/accuracy.hpp"
#include "value_objects/evaluation.hpp"
#include "value_objects/expression.hpp"
#include "value_objects/function_definition.hpp"
#include "value_objects/sample.hpp"
#include "value_objects/sample_columns.hpp"

// Measures how general a model is: the share of output bits it gives right on samples, which may be samples it never
// saw, and the share of samples it gives wholly right. Runs the model on every sample at once, with no step budget,
// and keeps nothing. No samples count as all right.
template<typename ITransposeSamples>
struct accuracy_measurer {
    accuracy_measurer(ITransposeSamples& transpose_samples);
    accuracy measure_accuracy(const function_definition& model, const std::vector<sample>& samples) const;
private:
    ITransposeSamples& transpose_samples_;
};

#define ACCURACY_MEASURER_TEMPLATE template<typename ITransposeSamples>
#define ACCURACY_MEASURER accuracy_measurer<ITransposeSamples>

ACCURACY_MEASURER_TEMPLATE
ACCURACY_MEASURER::accuracy_measurer(ITransposeSamples& transpose_samples)
    : transpose_samples_(transpose_samples) {}

ACCURACY_MEASURER_TEMPLATE
accuracy ACCURACY_MEASURER::measure_accuracy(const function_definition& model,
                                             const std::vector<sample>& samples) const {
    if (samples.empty()) return accuracy{.bits = 1.0, .rows = 1.0};
    const sample_columns measured = transpose_samples_.transpose_samples(samples);
    record call{.outputs = {}, .steps = 0, .evaluations = {}};
    size_t remaining_steps = std::numeric_limits<size_t>::max();
    model.callable(call, remaining_steps, measured.inputs);
    const evaluation& made = *call.evaluations.back();
    std::vector<bool> rows_right(samples.size(), true);
    size_t right = 0;
    for (size_t output = 0; output < measured.outputs.bits.size(); ++output) {
        const std::vector<bool>& given = made.records.at(model.expression->roots[output]).outputs;
        for (size_t row = 0; row < samples.size(); ++row) {
            const bool bit_right = given[row] == measured.outputs.bits[output][row];
            right += bit_right ? 1 : 0;
            rows_right[row] = rows_right[row] && bit_right;
        }
    }
    size_t right_rows = 0;
    for (const bool row_right : rows_right)
        right_rows += row_right ? 1 : 0;
    const size_t total = samples.size() * measured.outputs.bits.size();
    const double bits = total == 0 ? 1.0 : static_cast<double>(right) / static_cast<double>(total);
    const double rows = static_cast<double>(right_rows) / static_cast<double>(samples.size());
    return accuracy{.bits = bits, .rows = rows};
}

#undef ACCURACY_MEASURER_TEMPLATE
#undef ACCURACY_MEASURER

#endif
