#ifndef COLUMN_FITTER_HPP
#define COLUMN_FITTER_HPP

#include <cstddef>
#include <optional>
#include "value_objects/evaluation.hpp"
#include "value_objects/example_columns.hpp"
#include "value_objects/function_definition.hpp"

// Calls a definition on the inputs of examples, all at once, under a step counter each example has, and returns the
// record of that call: its outputs, its step, the evaluations it made. Returns nothing, and leaves nothing behind, if
// its output is not some example's or the call was abandoned. The counter keeps what each example spent either way.
struct column_fitter {
    std::optional<record> fit_columns(const function_definition& fitted, const example_columns& seen,
                                      size_t& remaining_steps) const;
};

#endif
