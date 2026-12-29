#ifndef RICHTER_BENIOFF_SETTINGS_HPP
#define RICHTER_BENIOFF_SETTINGS_HPP

#include <cstddef>
#include "value_objects/richter_dag_settings.hpp"

// Every knob of Benioff: those of the solver over shared syntax, whose moves it makes and whose seed draws its
// choices; how many helper moves in a thousand reuse a helper, the rest creating one; the temperature at which a set
// of wires is chosen by how many it has; and how it goes back: how many moves lie between two checkpoints, how many
// checkpoints are kept, and how many nodes larger than a checkpoint the model is when going back to it is as likely as
// going on; and how many cuts creating a helper samples for a partner.
struct richter_benioff_settings {
    richter_dag_settings dag;
    size_t reuse_permille;
    double wire_temperature;
    size_t checkpoint_interval;
    size_t checkpoint_capacity;
    size_t backtrack_tolerance;
    size_t partner_samples;
    auto operator<=>(const richter_benioff_settings&) const = default;
};

#endif
