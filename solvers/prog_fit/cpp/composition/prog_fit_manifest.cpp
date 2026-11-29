#include "composition/prog_fit_manifest.hpp"

prog_fit_manifest::prog_fit_manifest(const std::vector<prog_sample>& samples,
                                     const poly_limits& limits,
                                     size_t frontier_capacity)
    : kernel_(limits)
    , rule_set_(kernel_, samples)
    , record_()
    , expander_(rule_set_.rules_, kernel_.cost_measurer_, record_, record_, record_, record_, record_, rule_set_.initial_,
                frontier_capacity)
    , tracer_(record_) {}
