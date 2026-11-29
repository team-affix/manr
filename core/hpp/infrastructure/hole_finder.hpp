#ifndef HOLE_FINDER_HPP
#define HOLE_FINDER_HPP

#include "value_objects/expr.hpp"

// The first free variable `?n` of an expression in preorder, or nullptr when it holds none.
struct hole_finder {
    const expr::var* find_hole(const expr* e) const;
};

#endif
