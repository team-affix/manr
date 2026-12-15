#ifndef EXAMPLE_FITTER_HPP
#define EXAMPLE_FITTER_HPP

#include <cstddef>
#include <optional>
#include "value_objects/evaluation.hpp"
#include "value_objects/evaluation_failure.hpp"
#include "value_objects/example.hpp"
#include "value_objects/function_definition.hpp"

// Calls a definition on an example's inputs, under a step counter, and returns the record of that call: its output,
// its step, the evaluations it made. Returns nothing, and leaves nothing behind, if the output is not the example's
// or the call was abandoned. The counter keeps what was spent either way.
struct example_fitter {
    std::optional<record> fit_example(const function_definition& fitted, const example& seen,
                                      size_t& remaining_steps) const;
};


#endif
