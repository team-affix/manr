#include "composition/poly_baseline_rules_manifest.hpp"

poly_baseline_rules_manifest::poly_baseline_rules_manifest(kernel_t& kernel, const std::string& problem)
    : poly_rules_(kernel)
    , initial_(kernel.parser_.parse(problem)) {}
