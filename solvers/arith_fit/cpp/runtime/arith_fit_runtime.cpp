#include "runtime/arith_fit_runtime.hpp"
#include <sstream>

arith_fit_runtime::arith_fit_runtime(
    const std::vector<arith_sample>& samples,
    size_t frontier_capacity)
    : manifest_(samples, frontier_capacity) {}

bool arith_fit_runtime::next() {
    return manifest_.expander_.expand();
}

std::string arith_fit_runtime::initial() const {
    return print(manifest_.rule_set_.initial_);
}

std::string arith_fit_runtime::best() const {
    return print(manifest_.record_.best());
}

size_t arith_fit_runtime::best_cost() const {
    return manifest_.record_.best_cost();
}

size_t arith_fit_runtime::rewrites() const {
    return manifest_.record_.steps();
}

std::vector<std::string> arith_fit_runtime::derivation() const {
    std::vector<std::string> steps;
    for (const expr* step : manifest_.tracer_.trace(manifest_.record_.best()))
        steps.push_back(print(step));
    return steps;
}

std::string arith_fit_runtime::print(const expr* e) const {
    std::ostringstream os;
    manifest_.kernel_.printer_.print(os, e);
    return os.str();
}
