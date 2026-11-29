#include "runtime/poly_reduce_runtime.hpp"
#include <sstream>

poly_reduce_runtime::poly_reduce_runtime(
    const std::string& problem,
    const poly_limits& limits,
    size_t frontier_capacity)
    : manifest_(problem, limits, frontier_capacity) {}

bool poly_reduce_runtime::next() {
    return manifest_.expander_.expand();
}

std::string poly_reduce_runtime::initial() const {
    return print(manifest_.rule_set_.initial_);
}

std::string poly_reduce_runtime::best() const {
    return print(manifest_.record_.best());
}

size_t poly_reduce_runtime::best_cost() const {
    return manifest_.record_.best_cost();
}

size_t poly_reduce_runtime::rewrites() const {
    return manifest_.record_.steps();
}

std::vector<std::string> poly_reduce_runtime::derivation() const {
    std::vector<std::string> steps;
    for (const expr* step : manifest_.tracer_.trace(manifest_.record_.best()))
        steps.push_back(print(step));
    return steps;
}

std::string poly_reduce_runtime::print(const expr* e) const {
    std::ostringstream os;
    manifest_.kernel_.printer_.print(os, e);
    return os.str();
}
