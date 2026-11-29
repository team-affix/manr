#ifndef LIST_FIT_MANIFEST_HPP
#define LIST_FIT_MANIFEST_HPP

#include <cstddef>
#include <vector>
#include "composition/list_fit_rules_manifest.hpp"
#include "composition/poly_kernel_manifest.hpp"
#include "infrastructure/best_first_expander.hpp"
#include "infrastructure/derivation_tracer.hpp"
#include "infrastructure/search_record.hpp"
#include "infrastructure/expr_cost_measurer.hpp"
#include "value_objects/list_sample.hpp"
#include "value_objects/poly_fit_limits.hpp"
#include "value_objects/poly_limits.hpp"

// Fits list programs to data under best-first search.
struct list_fit_manifest {
    using rule_set_t = list_fit_rules_manifest;
    using expander_base_t = best_first_expander<rule_set_t::rules_t, expr_cost_measurer, search_record, search_record,
                                                search_record, search_record, search_record>;
    struct expander_t : expander_base_t {
        using expander_base_t::expander_base_t;
    };
    struct tracer_t : derivation_tracer<search_record> {
        using derivation_tracer<search_record>::derivation_tracer;
    };

    list_fit_manifest(const std::vector<list_sample>& samples,
                      const poly_limits& limits,
                      const poly_fit_limits& fit_limits,
                      size_t frontier_capacity);

    poly_kernel_manifest kernel_;
    rule_set_t rule_set_;
    search_record record_;
    expander_t expander_;
    tracer_t tracer_;
};

#endif
