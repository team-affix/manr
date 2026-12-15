#ifndef SAMPLE_FITTER_HPP
#define SAMPLE_FITTER_HPP

#include <cstddef>
#include <optional>
#include "value_objects/evaluation.hpp"
#include "value_objects/function_definition.hpp"
#include "value_objects/sample.hpp"

// Calls a model on a sample's inputs, under a step counter, and returns the record of that call: its step and the
// evaluation of the model's expression. Returns nothing, and leaves nothing behind, if any root of that evaluation
// does not give the sample's output bit of its place, or the call was abandoned. The counter keeps what was spent
// either way.
struct sample_fitter {
    std::optional<record> fit_sample(const function_definition& model, const sample& seen,
                                     size_t& remaining_steps) const;
};

#endif
