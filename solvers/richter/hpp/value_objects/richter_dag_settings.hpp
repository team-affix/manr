#ifndef RICHTER_DAG_SETTINGS_HPP
#define RICHTER_DAG_SETTINGS_HPP

#include <compare>
#include <cstddef>
#include "value_objects/richter_settings.hpp"

// Every knob of a Richter search over shared syntax: those of the tree's search; how often, in thousandths, a cut or a
// merge takes every usage of its node rather than one drawn alike; and how often, in thousandths of the iterations, two
// nodes that compute the same bits are merged.
struct richter_dag_settings {
    richter_settings richter;
    size_t all_usages_permille;
    size_t merge_permille;
    auto operator<=>(const richter_dag_settings&) const = default;
};

#endif
