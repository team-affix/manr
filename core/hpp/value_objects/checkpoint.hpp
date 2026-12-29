#ifndef CHECKPOINT_HPP
#define CHECKPOINT_HPP

#include <cstddef>
#include <memory>
#include "value_objects/function_definition.hpp"

// A model as it was at some move of a search, kept aside so the search can go back to it: a deep copy of it, which
// later moves do not change, and how many nodes it had.
struct checkpoint {
    std::shared_ptr<const function_definition> model;
    size_t size;
    auto operator<=>(const checkpoint&) const = default;
};

#endif
