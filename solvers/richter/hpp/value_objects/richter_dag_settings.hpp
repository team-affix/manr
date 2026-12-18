#ifndef RICHTER_DAG_SETTINGS_HPP
#define RICHTER_DAG_SETTINGS_HPP

#include <compare>
#include <cstddef>
#include "value_objects/richter_settings.hpp"

// Every knob of a Richter search over shared syntax: those of the tree's search, and how often, in thousandths of the
// iterations, two nodes that compute the same bits are merged. A cut or a merge always takes every usage of its node.
struct richter_dag_settings {
    richter_settings richter;
    size_t merge_permille;
    auto operator<=>(const richter_dag_settings&) const = default;
};

#endif
