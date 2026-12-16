#ifndef SAMPLE_TRANSPOSER_HPP
#define SAMPLE_TRANSPOSER_HPP

#include <vector>
#include "value_objects/sample.hpp"
#include "value_objects/sample_columns.hpp"

// Turns samples, held row by row, into columns: one column per input and one per output, each a bit per sample, in
// the samples' order. Every sample must have as many inputs, and as many outputs, as the first.
struct sample_transposer {
    sample_columns transpose_samples(const std::vector<sample>& samples) const;
};

#endif
