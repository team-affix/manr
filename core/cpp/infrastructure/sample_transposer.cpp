#include "infrastructure/sample_transposer.hpp"
#include <cstddef>
#include "debug_assert.hpp"

sample_columns sample_transposer::transpose_samples(const std::vector<sample>& samples) const {
    const size_t row_count = samples.size();
    const size_t input_count = samples.empty() ? 0 : samples.front().inputs.size();
    const size_t output_count = samples.empty() ? 0 : samples.front().outputs.size();
    sample_columns made{.inputs = columns{.row_count = row_count,
                                          .bits = std::vector<std::vector<bool>>(input_count,
                                                                                 std::vector<bool>(row_count))},
                        .outputs = columns{.row_count = row_count,
                                           .bits = std::vector<std::vector<bool>>(output_count,
                                                                                  std::vector<bool>(row_count))}};
    for (size_t row = 0; row < row_count; ++row) {
        DEBUG_ASSERT(samples[row].inputs.size() == input_count);
        DEBUG_ASSERT(samples[row].outputs.size() == output_count);
        for (size_t input = 0; input < input_count; ++input)
            made.inputs.bits[input][row] = samples[row].inputs[input];
        for (size_t output = 0; output < output_count; ++output)
            made.outputs.bits[output][row] = samples[row].outputs[output];
    }
    return made;
}
