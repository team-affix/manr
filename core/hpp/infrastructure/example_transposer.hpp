#ifndef EXAMPLE_TRANSPOSER_HPP
#define EXAMPLE_TRANSPOSER_HPP

#include <vector>
#include "value_objects/example.hpp"
#include "value_objects/example_columns.hpp"

// Turns examples, held row by row, into columns: one column per input and the output's, each a bit per example, in
// the examples' order. Every example must have as many inputs as the first. The mirror image of the column
// transposer.
struct example_transposer {
    example_columns transpose_examples(const std::vector<example>& examples) const;
};

#endif
