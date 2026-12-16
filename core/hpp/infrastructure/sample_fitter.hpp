#ifndef SAMPLE_FITTER_HPP
#define SAMPLE_FITTER_HPP

#include <cstddef>
#include <optional>
#include "value_objects/evaluation.hpp"
#include "value_objects/function_definition.hpp"
#include "value_objects/sample_columns.hpp"

// Calls a model on the inputs of samples, all at once, under a step counter each sample has, and returns the record
// of that call: its step and the evaluation of the model's expression. Returns nothing, and leaves nothing behind, if
// any root of that evaluation does not give, on some sample, that sample's output bit of its place, or the call was
// abandoned. The counter keeps what each sample spent either way.
struct sample_fitter {
    std::optional<record> fit_samples(const function_definition& model, const sample_columns& seen,
                                      size_t& remaining_steps) const;
};

#endif
