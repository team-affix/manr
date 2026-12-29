#ifndef RICHTER_BENIOFF_SETTINGS_HPP
#define RICHTER_BENIOFF_SETTINGS_HPP

#include <cstddef>
#include "value_objects/richter_dag_settings.hpp"

// Every knob of Benioff: those of the solver over shared syntax, whose moves it makes and whose seed draws its
// choices; the temperature at which a set of wires is chosen by how many it has; and how it goes back: how many moves
// lie between two checkpoints, how many checkpoints are kept, and how much larger than a checkpoint, in thousandths,
// the model is when going back to it is as likely as going on.
struct richter_benioff_settings {
    richter_dag_settings dag;
    double wire_temperature;
    size_t checkpoint_interval;
    size_t checkpoint_capacity;
    size_t backtrack_tolerance_permille;
    auto operator<=>(const richter_benioff_settings&) const = default;
};

#endif
