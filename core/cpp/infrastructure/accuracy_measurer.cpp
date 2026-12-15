#include "infrastructure/accuracy_measurer.hpp"
#include <cstddef>
#include <limits>
#include "value_objects/evaluation.hpp"
#include "value_objects/expression.hpp"


accuracy accuracy_measurer::measure_accuracy(const function_definition& model, const std::vector<sample>& samples) const {
    size_t right = 0;
    size_t total = 0;
    size_t right_rows = 0;
    for (const sample& measured : samples) {
        record call{.output = false, .steps = 0, .evaluations = {}};
        size_t remaining_steps = std::numeric_limits<size_t>::max();
        model.callable(call, remaining_steps, measured.inputs);
        const evaluation& made = *call.evaluations.back();
        bool row_right = true;
        for (size_t index = 0; index < measured.outputs.size(); ++index) {
            const bool bit_right = made.records.at(model.expression->roots[index]).output == measured.outputs[index];
            right += bit_right ? 1 : 0;
            row_right = row_right && bit_right;
            ++total;
        }
        right_rows += row_right ? 1 : 0;
    }
    const double bits = total == 0 ? 1.0 : static_cast<double>(right) / static_cast<double>(total);
    const double rows = samples.empty() ? 1.0 : static_cast<double>(right_rows) / static_cast<double>(samples.size());
    return accuracy{.bits = bits, .rows = rows};
}
