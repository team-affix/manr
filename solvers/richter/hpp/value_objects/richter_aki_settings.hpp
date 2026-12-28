#ifndef RICHTER_AKI_SETTINGS_HPP
#define RICHTER_AKI_SETTINGS_HPP

#include <cstddef>
#include "value_objects/richter_oldham_settings.hpp"
#include "value_objects/richter_monte_carlo_settings.hpp"

// Every knob of Aki: those of Oldham, whose moves it makes, those of the tree search that chooses them, and how deep an
// episode goes: so many moves at first, and so many more every so many episodes.
struct richter_aki_settings {
    richter_oldham_settings oldham;
    richter_monte_carlo_settings monte_carlo;
    size_t move_increment;
    size_t episodes_per_increment;
    auto operator<=>(const richter_aki_settings&) const = default;
};

#endif
