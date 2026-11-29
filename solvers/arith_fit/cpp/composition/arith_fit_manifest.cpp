#include "composition/arith_fit_manifest.hpp"

arith_fit_manifest::arith_fit_manifest(const std::vector<arith_sample>& samples, size_t frontier_capacity)
    : kernel_()
    , rule_set_(kernel_, samples)
    , record_()
    , expander_(rule_set_.rules_, kernel_.cost_measurer_, record_, record_, record_, record_, record_, rule_set_.initial_,
                frontier_capacity)
    , tracer_(record_) {}
