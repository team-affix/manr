#ifndef EXPR_HPP
#define EXPR_HPP

#include <compare>
#include <cstdint>
#include <vector>

// A closed expression: a functor applied to its arguments. There are no free variables.
struct expr {
    uint32_t id;
    std::vector<const expr*> args;
    auto operator<=>(const expr&) const = default;
};

#endif
