#ifndef ACCURACY_MEASURER_HPP
#define ACCURACY_MEASURER_HPP

#include <cstddef>
#include <limits>
#include <utility>
#include <vector>
#include "value_objects/accuracy.hpp"
#include "value_objects/bit_column.hpp"
#include "value_objects/evaluation.hpp"
#include "value_objects/expression.hpp"
#include "value_objects/function_definition.hpp"
#include "value_objects/sample.hpp"
#include "value_objects/sample_columns.hpp"

// Measures how general a model is on samples, which may be samples it never saw: the share of output bits it gives
// right, the share of samples it gives wholly right, and where it is wrong, by sample and by output bit. Runs the
// model on every sample at once, with no step budget, and keeps nothing. No samples count as all right.
template<typename ITransposeSamples, typename IReadBit>
struct accuracy_measurer {
    accuracy_measurer(ITransposeSamples& transpose_samples, IReadBit& read_bit);
    accuracy measure_accuracy(const function_definition& model, const std::vector<sample>& samples) const;
private:
    ITransposeSamples& transpose_samples_;
    IReadBit& read_bit_;
};

#define ACCURACY_MEASURER_TEMPLATE template<typename ITransposeSamples, typename IReadBit>
#define ACCURACY_MEASURER accuracy_measurer<ITransposeSamples, IReadBit>

ACCURACY_MEASURER_TEMPLATE
ACCURACY_MEASURER::accuracy_measurer(ITransposeSamples& transpose_samples, IReadBit& read_bit)
    : transpose_samples_(transpose_samples)
    , read_bit_(read_bit) {}

ACCURACY_MEASURER_TEMPLATE
accuracy ACCURACY_MEASURER::measure_accuracy(const function_definition& model,
                                             const std::vector<sample>& samples) const {
    if (samples.empty()) return accuracy{.bits = 1.0, .rows = 1.0, .wrong_bits_by_row = {}, .wrong_rows_by_bit = {}};
    const sample_columns measured = transpose_samples_.transpose_samples(samples);
    record call{.outputs = {}, .steps = 0, .evaluations = {}};
    size_t remaining_steps = std::numeric_limits<size_t>::max();
    model.callable(call, remaining_steps, measured.inputs);
    const evaluation& made = *call.evaluations.back();
    std::vector<size_t> wrong_bits_by_row(samples.size(), 0);
    std::vector<size_t> wrong_rows_by_bit(measured.outputs.bits.size(), 0);
    size_t wrong = 0;
    for (size_t output = 0; output < measured.outputs.bits.size(); ++output) {
        const bit_column& given = made.records.at(model.expression->roots[output]).outputs;
        for (size_t row = 0; row < samples.size(); ++row) {
            const bool right = read_bit_.read_bit(given, row) == read_bit_.read_bit(measured.outputs.bits[output], row);
            if (right) continue;
            ++wrong;
            ++wrong_bits_by_row[row];
            ++wrong_rows_by_bit[output];
        }
    }
    size_t right_rows = 0;
    for (const size_t row_wrong : wrong_bits_by_row)
        right_rows += row_wrong == 0 ? 1 : 0;
    const size_t total = samples.size() * measured.outputs.bits.size();
    const double bits = total == 0 ? 1.0 : static_cast<double>(total - wrong) / static_cast<double>(total);
    const double rows = static_cast<double>(right_rows) / static_cast<double>(samples.size());
    return accuracy{.bits = bits,
                    .rows = rows,
                    .wrong_bits_by_row = std::move(wrong_bits_by_row),
                    .wrong_rows_by_bit = std::move(wrong_rows_by_bit)};
}

#undef ACCURACY_MEASURER_TEMPLATE
#undef ACCURACY_MEASURER

#endif
