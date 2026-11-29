#ifndef ARITH_FIT_MANIFEST_HPP
#define ARITH_FIT_MANIFEST_HPP

#include <cstddef>
#include <vector>
#include "composition/arith_fit_rules_manifest.hpp"
#include "composition/arith_kernel_manifest.hpp"
#include "infrastructure/best_first_expander.hpp"
#include "infrastructure/derivation_tracer.hpp"
#include "infrastructure/search_record.hpp"
#include "infrastructure/expr_cost_measurer.hpp"
#include "value_objects/arith_sample.hpp"

// Fits integer samples with the smallest arithmetic expression best-first search finds.
struct arith_fit_manifest {
    using rule_set_t = arith_fit_rules_manifest;
    using expander_base_t = best_first_expander<rule_set_t::rules_t, expr_cost_measurer, search_record, search_record,
                                                search_record, search_record, search_record>;
    struct expander_t : expander_base_t {
        using expander_base_t::expander_base_t;
    };
    struct tracer_t : derivation_tracer<search_record> {
        using derivation_tracer<search_record>::derivation_tracer;
    };

    arith_fit_manifest(const std::vector<arith_sample>& samples, size_t frontier_capacity);

    arith_kernel_manifest kernel_;
    rule_set_t rule_set_;
    search_record record_;
    expander_t expander_;
    tracer_t tracer_;
};

#endif
