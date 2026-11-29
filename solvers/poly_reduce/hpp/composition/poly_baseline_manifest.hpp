#ifndef POLY_BASELINE_MANIFEST_HPP
#define POLY_BASELINE_MANIFEST_HPP

#include <cstddef>
#include <string>
#include "composition/poly_kernel_manifest.hpp"
#include "composition/poly_local_rules_manifest.hpp"
#include "infrastructure/best_first_expander.hpp"
#include "infrastructure/derivation_tracer.hpp"
#include "infrastructure/search_record.hpp"
#include "infrastructure/expr_cost_measurer.hpp"
#include "value_objects/expr.hpp"
#include "value_objects/poly_limits.hpp"

// Baseline: low-level rules only, under best-first search. The problem is infix polynomial text.
struct poly_baseline_manifest {
    using rule_set_t = poly_local_rules_manifest;
    using expander_base_t = best_first_expander<rule_set_t::rules_t, expr_cost_measurer, search_record, search_record,
                                                search_record, search_record, search_record>;
    struct expander_t : expander_base_t {
        using expander_base_t::expander_base_t;
    };
    struct tracer_t : derivation_tracer<search_record> {
        using derivation_tracer<search_record>::derivation_tracer;
    };

    poly_baseline_manifest(const std::string& problem, const poly_limits& limits, size_t frontier_capacity);

    poly_kernel_manifest kernel_;
    rule_set_t rule_set_;
    const expr* initial_;
    search_record record_;
    expander_t expander_;
    tracer_t tracer_;
};

#endif
