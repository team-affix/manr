#include "composition/poly_reduce_manifest.hpp"

poly_reduce_manifest::poly_reduce_manifest(
    const std::string& problem, const poly_limits& limits, size_t frontier_capacity)
    : kernel_(limits)
    , rule_set_(kernel_)
    , initial_(kernel_.parser_.parse(problem))
    , record_()
    , expander_(rule_set_.rules_, kernel_.cost_measurer_, record_, record_, record_, record_, record_, initial_,
                frontier_capacity)
    , tracer_(record_) {}
