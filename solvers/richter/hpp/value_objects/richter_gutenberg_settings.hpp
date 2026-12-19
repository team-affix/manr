#ifndef RICHTER_GUTENBERG_SETTINGS_HPP
#define RICHTER_GUTENBERG_SETTINGS_HPP

#include <compare>
#include <cstddef>
#include "value_objects/richter_dag_settings.hpp"

// Every knob of Gutenberg, a Richter search over shared syntax whose cuts may be rewired: those of the search over
// shared syntax; the temperature at which a set of wires is chosen by how many it has; how many candidates the random
// wire proposer draws at most and how many the extending one adds to a cut's own wires (0 leaves that proposer out).
struct richter_gutenberg_settings {
    richter_dag_settings dag;
    double wire_temperature;
    size_t max_drawn_wires;
    size_t added_wires;
    auto operator<=>(const richter_gutenberg_settings&) const = default;
};

#endif
