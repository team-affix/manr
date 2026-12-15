#ifndef FLAT_HEAT_STORE_HPP
#define FLAT_HEAT_STORE_HPP

#include <cstddef>
#include "value_objects/node_id.hpp"

// Holds every node at the same heat, the most: a cut drawn with it is drawn from anywhere in the model, heedless of
// where it changed.
struct flat_heat_store {
    size_t get_heat(node_id id) const;
};

#endif
