#ifndef RICHTER_AKI_SETTINGS_HPP
#define RICHTER_AKI_SETTINGS_HPP

#include <cstddef>
#include "value_objects/richter_dag_settings.hpp"
#include "value_objects/richter_monte_carlo_settings.hpp"

// Every knob of Aki: those of the solver over shared syntax, whose moves it makes; the temperature at which a set of
// wires is chosen by how many it has; those of the tree search that chooses the moves; and how deep an episode goes:
// so many moves at first, and so many more every so many episodes.
struct richter_aki_settings {
    richter_dag_settings dag;
    double wire_temperature;
    richter_monte_carlo_settings monte_carlo;
    size_t move_increment;
    size_t episodes_per_increment;
    auto operator<=>(const richter_aki_settings&) const = default;
};

#endif
