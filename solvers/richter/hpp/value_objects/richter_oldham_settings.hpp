#ifndef RICHTER_OLDHAM_SETTINGS_HPP
#define RICHTER_OLDHAM_SETTINGS_HPP

#include <cstddef>
#include "value_objects/richter_mallet_settings.hpp"

// Every knob of Oldham: those of Mallet, and the minimum wire proposer's limits: the most wires in a set it proposes,
// how many of the most informative candidates it draws on, and how many wires it may try to add before it gives up.
struct richter_oldham_settings {
    richter_mallet_settings mallet;
    size_t max_wire_set_size;
    size_t wire_pool_size;
    size_t max_wire_set_tries;
    auto operator<=>(const richter_oldham_settings&) const = default;
};

#endif
