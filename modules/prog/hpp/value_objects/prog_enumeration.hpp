#ifndef PROG_ENUMERATION_HPP
#define PROG_ENUMERATION_HPP

#include <compare>
#include <cstddef>
#include <vector>
#include "value_objects/expr.hpp"
#include "value_objects/prog_spec.hpp"

// One bottom-up enumeration: terms built over `envs` (the values of the variables in scope, innermost last), of the
// type the `exemplars` share, at most `max_size` nodes and `max_terms` terms in all. Without `frames`, a term is a
// program: `envs` are `spec`'s first environments (the probes), and the term must meet `spec` at every environment.
// With `frames`, a term is the content of the hole `marker`, `envs` its own scope, and the first frame that, filled
// with it, meets `spec` is the result.
struct prog_enumeration {
    std::vector<std::vector<const expr*>> envs;
    std::vector<const expr*> exemplars;
    prog_spec spec;
    std::vector<const expr*> frames;
    const expr* marker;
    size_t max_size;
    size_t max_terms;
    auto operator<=>(const prog_enumeration&) const = default;
};

#endif
