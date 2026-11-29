#include "composition/poly_reduce_rules_manifest.hpp"

poly_reduce_rules_manifest::poly_reduce_rules_manifest(kernel_t& kernel, const std::string& problem)
    : poly_rules_(kernel)
    , initial_(kernel.parser_.parse(problem)) {}
