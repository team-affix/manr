#ifndef RICHTER_DECOMPOSING_SETTINGS_HPP
#define RICHTER_DECOMPOSING_SETTINGS_HPP

#include <compare>
#include <cstddef>
#include "value_objects/richter_dag_settings.hpp"

// Every knob of a Richter search over shared syntax that also decomposes: those of the search over shared syntax, and
// how many pairs of inputs the decomposing synthesizer tries at each level and how deep its decompositions nest.
struct richter_decomposing_settings {
    richter_dag_settings dag;
    size_t max_splits;
    size_t max_decompositions;
    auto operator<=>(const richter_decomposing_settings&) const = default;
};

#endif
