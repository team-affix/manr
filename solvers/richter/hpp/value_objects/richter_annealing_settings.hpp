#ifndef RICHTER_ANNEALING_SETTINGS_HPP
#define RICHTER_ANNEALING_SETTINGS_HPP

#include <compare>
#include <cstddef>
#include "value_objects/richter_settings.hpp"

// Every knob of a Richter search on an annealing schedule: those of the plain search, whose temperature and growing
// laws' share are the cold values; the hot values a cycle starts at; how many moves a cycle holds them, and how many
// it then cools over; and how much, in thousandths, of each peak's lift above cold the next cycle's peak keeps.
struct richter_annealing_settings {
    richter_settings richter;
    double hot_temperature;
    size_t hot_growing_law_permille;
    size_t hot_moves;
    size_t cooling_moves;
    size_t decay_permille;
    auto operator<=>(const richter_annealing_settings&) const = default;
};

#endif
