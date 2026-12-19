#include "infrastructure/sample_transposer.hpp"
#include <cstddef>
#include "debug_assert.hpp"

sample_columns sample_transposer::transpose_samples(const std::vector<sample>& samples) const {
    const size_t row_count = samples.size();
    const size_t input_count = samples.empty() ? 0 : samples.front().inputs.size();
    const size_t output_count = samples.empty() ? 0 : samples.front().outputs.size();
    std::vector<std::vector<bool>> inputs(input_count, std::vector<bool>(row_count));
    std::vector<std::vector<bool>> outputs(output_count, std::vector<bool>(row_count));
    for (size_t row = 0; row < row_count; ++row) {
        DEBUG_ASSERT(samples[row].inputs.size() == input_count);
        DEBUG_ASSERT(samples[row].outputs.size() == output_count);
        for (size_t input = 0; input < input_count; ++input)
            inputs[input][row] = samples[row].inputs[input];
        for (size_t output = 0; output < output_count; ++output)
            outputs[output][row] = samples[row].outputs[output];
    }
    sample_columns made{.inputs = columns{.row_count = row_count, .bits = {}},
                        .outputs = columns{.row_count = row_count, .bits = {}}};
    for (const std::vector<bool>& input : inputs)
        made.inputs.bits.push_back(bit_column::pack(input));
    for (const std::vector<bool>& output : outputs)
        made.outputs.bits.push_back(bit_column::pack(output));
    return made;
}
