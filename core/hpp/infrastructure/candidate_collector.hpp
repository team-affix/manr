#ifndef CANDIDATE_COLLECTOR_HPP
#define CANDIDATE_COLLECTOR_HPP

#include <memory>
#include <tuple>
#include <vector>
#include "value_objects/example.hpp"
#include "value_objects/function_definition.hpp"
#include "value_objects/function_signature.hpp"

// Collects candidates for a data set from every synthesizer it is given, in order: each proposes at most one, and
// one that has none is skipped. The synthesizers share one capability, so they are one pack.
template<typename... ISynthesize>
struct candidate_collector {
    candidate_collector(ISynthesize&... synthesizers);
    std::vector<std::shared_ptr<const function_definition>> collect_candidates(
        const function_signature& signature, const std::vector<example>& rows) const;
private:
    std::tuple<ISynthesize&...> synthesizers_;
};

#define CANDIDATE_COLLECTOR_TEMPLATE template<typename... ISynthesize>
#define CANDIDATE_COLLECTOR candidate_collector<ISynthesize...>

CANDIDATE_COLLECTOR_TEMPLATE
CANDIDATE_COLLECTOR::candidate_collector(ISynthesize&... synthesizers)
    : synthesizers_(synthesizers...) {}

CANDIDATE_COLLECTOR_TEMPLATE
std::vector<std::shared_ptr<const function_definition>> CANDIDATE_COLLECTOR::collect_candidates(
    const function_signature& signature, const std::vector<example>& rows) const {
    using proposals_t = std::vector<std::shared_ptr<const function_definition>>;
    const proposals_t proposed = std::apply(
        [&](auto&... synthesizer) { return proposals_t{synthesizer.synthesize(signature, rows)...}; }, synthesizers_);
    std::vector<std::shared_ptr<const function_definition>> candidates;
    for (const std::shared_ptr<const function_definition>& made : proposed)
        if (made != nullptr) candidates.push_back(made);
    return candidates;
}

#undef CANDIDATE_COLLECTOR_TEMPLATE
#undef CANDIDATE_COLLECTOR

#endif
