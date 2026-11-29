#ifndef POLY_LOCAL_RULES_MANIFEST_HPP
#define POLY_LOCAL_RULES_MANIFEST_HPP

#include "composition/poly_kernel_manifest.hpp"
#include "infrastructure/expr_pool.hpp"
#include "infrastructure/combined_detector.hpp"
#include "infrastructure/subterm_detector.hpp"
#include "rules/poly_local_rules.hpp"

// The baseline rule set: only the low-level local rules, applied at every position. No detectors.
struct poly_local_rules_manifest {
    using kernel_t = poly_kernel_manifest;

    // ---- rules: add a rule's type here, then to `local_rules_t` (every position) or `root_rules_t` (the root) ----
    struct low_level_t : poly_local_rules<arith_literal_table, kernel_t::literal_maker_t, expr_pool> {
        using poly_local_rules<arith_literal_table, kernel_t::literal_maker_t, expr_pool>::poly_local_rules;
    };

    // ---- the rule lists ----
    using local_rules_base_t = combined_detector<
        low_level_t>;
    struct local_rules_t : local_rules_base_t {
        using local_rules_base_t::local_rules_base_t;
    };
    struct root_rules_t : combined_detector<> {
        using combined_detector<>::combined_detector;
    };
    struct subterms_t : subterm_detector<local_rules_t, expr_pool> {
        using subterm_detector<local_rules_t, expr_pool>::subterm_detector;
    };
    struct rules_t : combined_detector<subterms_t, root_rules_t> {
        using combined_detector<subterms_t, root_rules_t>::combined_detector;
    };

    poly_local_rules_manifest(kernel_t& kernel);

    // rules
    low_level_t low_level_;
    // the rule lists
    local_rules_t local_rules_;
    root_rules_t root_rules_;
    subterms_t subterms_;
    rules_t rules_;
};

#endif
