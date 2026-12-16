#include "infrastructure/example_transposer.hpp"
#include <cstddef>
#include "debug_assert.hpp"

example_columns example_transposer::transpose_examples(const std::vector<example>& examples) const {
    const size_t row_count = examples.size();
    const size_t input_count = examples.empty() ? 0 : examples.front().inputs.size();
    example_columns made{
        .inputs = columns{.row_count = row_count,
                          .bits = std::vector<std::vector<bool>>(input_count, std::vector<bool>(row_count))},
        .output = std::vector<bool>(row_count)};
    for (size_t row = 0; row < row_count; ++row) {
        DEBUG_ASSERT(examples[row].inputs.size() == input_count);
        for (size_t input = 0; input < input_count; ++input)
            made.inputs.bits[input][row] = examples[row].inputs[input];
        made.output[row] = examples[row].output;
    }
    return made;
}
