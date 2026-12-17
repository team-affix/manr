#ifndef RICHTER_DAG_SETTINGS_HPP
#define RICHTER_DAG_SETTINGS_HPP

#include <compare>
#include <cstddef>
#include "value_objects/richter_settings.hpp"

// Every knob of a Richter search over shared syntax: those of the tree's search, and how often, in thousandths, a cut
// takes every usage of its root rather than one drawn alike.
struct richter_dag_settings {
    richter_settings richter;
    size_t all_usages_permille;
    auto operator<=>(const richter_dag_settings&) const = default;
};

#endif
