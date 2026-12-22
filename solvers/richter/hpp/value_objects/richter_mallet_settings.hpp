#ifndef RICHTER_MALLET_SETTINGS_HPP
#define RICHTER_MALLET_SETTINGS_HPP

#include <cstddef>
#include "value_objects/richter_gutenberg_settings.hpp"

// Every knob of Mallet, Kanamori whose synthesis moves are deliberate: those of Kanamori, and how many cuts one
// synthesis move weighs before it writes the best.
struct richter_mallet_settings {
    richter_gutenberg_settings gutenberg;
    size_t deliberate_cuts;
    auto operator<=>(const richter_mallet_settings&) const = default;
};

#endif
