#include "composition/logic_fit_runtime.hpp"
#include <sstream>

logic_fit_runtime::logic_fit_runtime(
    size_t arity,
    const std::vector<poly_sample>& samples,
    const poly_limits& limits,
    size_t frontier_capacity)
    : manifest_(arity, samples, limits, frontier_capacity) {}

bool logic_fit_runtime::next() {
    return manifest_.expander_.expand();
}

std::string logic_fit_runtime::initial() const {
    return print(manifest_.rule_set_.initial_);
}

std::string logic_fit_runtime::best() const {
    return print(manifest_.record_.best());
}

size_t logic_fit_runtime::best_cost() const {
    return manifest_.record_.best_cost();
}

size_t logic_fit_runtime::rewrites() const {
    return manifest_.record_.steps();
}

std::vector<std::string> logic_fit_runtime::derivation() const {
    std::vector<std::string> steps;
    for (const expr* step : manifest_.tracer_.trace(manifest_.record_.best()))
        steps.push_back(print(step));
    return steps;
}

std::string logic_fit_runtime::print(const expr* e) const {
    std::ostringstream os;
    manifest_.kernel_.printer_.print(os, e);
    return os.str();
}
