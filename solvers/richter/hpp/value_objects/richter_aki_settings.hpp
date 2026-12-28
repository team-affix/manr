#ifndef RICHTER_AKI_SETTINGS_HPP
#define RICHTER_AKI_SETTINGS_HPP

#include <cstddef>
#include "value_objects/richter_mallet_settings.hpp"
#include "value_objects/richter_monte_carlo_settings.hpp"

// Every knob of Aki: those of Oldham, whose moves it makes, those of the tree search that chooses them, and how deep an
// episode goes: so many moves at first, one more every so many episodes, up to the most.
struct richter_aki_settings {
    richter_mallet_settings mallet;
    richter_monte_carlo_settings monte_carlo;
    size_t first_moves;
    size_t episodes_per_move;
    size_t most_moves;
    auto operator<=>(const richter_aki_settings&) const = default;
};

#endif
