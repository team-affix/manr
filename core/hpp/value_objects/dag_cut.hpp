#ifndef DAG_CUT_HPP
#define DAG_CUT_HPP

#include <compare>
#include <vector>
#include "value_objects/cut.hpp"
#include "value_objects/dag_usage.hpp"

// A cut of shared syntax: the part of the expression it covers, and which usages of its root a replacement takes, one
// or all of them. The other usages keep the root as it is.
struct dag_cut {
    ::cut cut;
    std::vector<dag_usage> usages;
    auto operator<=>(const dag_cut&) const = default;
};

#endif
