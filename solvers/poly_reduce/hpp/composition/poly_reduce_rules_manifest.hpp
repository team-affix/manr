#ifndef POLY_REDUCE_RULES_MANIFEST_HPP
#define POLY_REDUCE_RULES_MANIFEST_HPP

#include <string>
#include "composition/poly_kernel_manifest.hpp"
#include "composition/poly_rules_manifest.hpp"
#include "value_objects/expr.hpp"

// The rule set of a polynomial reduction search: `poly_rules_manifest` (every polynomial rule) and the problem, as
// infix polynomial text. `poly_rules_.rules_` is what a search injects and `initial_`, the parsed problem, is where
// it starts.
struct poly_reduce_rules_manifest {
    using kernel_t = poly_kernel_manifest;

    // ---- the rule lists ----
    using rules_t = poly_rules_manifest::rules_t;

    poly_reduce_rules_manifest(kernel_t& kernel, const std::string& problem);

    poly_rules_manifest poly_rules_;
    const expr* initial_;
};

#endif
