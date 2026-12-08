#ifndef STEP_COUNTER_HPP
#define STEP_COUNTER_HPP

#include <cstddef>
#include "value_objects/evaluation.hpp"

// Counts the steps a record took: its own, and those of every record in the evaluations it owns, all the way down.
struct step_counter {
    size_t count_steps(const record& counted) const;
};

#endif
