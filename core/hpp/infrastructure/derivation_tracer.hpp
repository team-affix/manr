#ifndef DERIVATION_TRACER_HPP
#define DERIVATION_TRACER_HPP

#include <algorithm>
#include <vector>
#include "value_objects/expr.hpp"

// The chain of rewrites from the initial expression to a reached one, initial first, read off the recorded parents.
template<typename IParent>
struct derivation_tracer {
    derivation_tracer(IParent& parent);
    std::vector<const expr*> trace(const expr* reached) const;
private:
    IParent& parent_;
};

#define DERIVATION_TRACER_TEMPLATE template<typename IParent>
#define DERIVATION_TRACER derivation_tracer<IParent>

DERIVATION_TRACER_TEMPLATE DERIVATION_TRACER::derivation_tracer(IParent& parent)
    : parent_(parent) {}

DERIVATION_TRACER_TEMPLATE std::vector<const expr*> DERIVATION_TRACER::trace(const expr* reached) const {
    std::vector<const expr*> chain;
    for (const expr* step = reached; step != nullptr; step = parent_.parent(step))
        chain.push_back(step);
    std::reverse(chain.begin(), chain.end());
    return chain;
}

#undef DERIVATION_TRACER
#undef DERIVATION_TRACER_TEMPLATE

#endif
