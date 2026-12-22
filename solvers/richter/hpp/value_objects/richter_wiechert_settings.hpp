#ifndef RICHTER_WIECHERT_SETTINGS_HPP
#define RICHTER_WIECHERT_SETTINGS_HPP

#include <cstddef>
#include "value_objects/richter_gutenberg_settings.hpp"

// Every knob of Wiechert, Kanamori on an annealing schedule: those of Kanamori, whose temperature and growing laws'
// share are the cold values; the hot values a cycle starts at; how many moves a cycle holds them, and how many it then
// cools over; and how much, in thousandths, of each peak's lift above cold the next cycle's peak keeps.
struct richter_wiechert_settings {
    richter_gutenberg_settings gutenberg;
    double hot_temperature;
    size_t hot_growing_law_permille;
    size_t hot_moves;
    size_t cooling_moves;
    size_t decay_permille;
    auto operator<=>(const richter_wiechert_settings&) const = default;
};

#endif
