#include "infrastructure/example_transposer.hpp"
#include <cstddef>
#include "debug_assert.hpp"

example_columns example_transposer::transpose_examples(const std::vector<example>& examples) const {
    const size_t row_count = examples.size();
    const size_t input_count = examples.empty() ? 0 : examples.front().inputs.size();
    std::vector<std::vector<bool>> inputs(input_count, std::vector<bool>(row_count));
    std::vector<bool> output(row_count);
    for (size_t row = 0; row < row_count; ++row) {
        DEBUG_ASSERT(examples[row].inputs.size() == input_count);
        for (size_t input = 0; input < input_count; ++input)
            inputs[input][row] = examples[row].inputs[input];
        output[row] = examples[row].output;
    }
    example_columns made{.inputs = columns{.row_count = row_count, .bits = {}}, .output = bit_column::pack(output)};
    for (const std::vector<bool>& input : inputs)
        made.inputs.bits.push_back(bit_column::pack(input));
    return made;
}
