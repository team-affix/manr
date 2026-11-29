#ifndef HOLE_COLLECTOR_HPP
#define HOLE_COLLECTOR_HPP

#include <cstdint>
#include <set>
#include "value_objects/expr.hpp"

// Adds the index of every free variable `?n` of an expression to `holes`.
struct hole_collector {
    void collect_holes(const expr* e, std::set<uint32_t>& holes) const;
};

#endif
