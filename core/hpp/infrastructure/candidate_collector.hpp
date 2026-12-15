#ifndef CANDIDATE_COLLECTOR_HPP
#define CANDIDATE_COLLECTOR_HPP

#include <memory>
#include <utility>
#include <vector>
#include "value_objects/example.hpp"
#include "value_objects/function_definition.hpp"
#include "value_objects/function_signature.hpp"
#include "value_objects/registered_synthesizer.hpp"

// Collects everything every registered synthesizer proposes for a data set, in the order they were registered.
template<typename IGetSynthesizers>
struct candidate_collector {
    candidate_collector(IGetSynthesizers& get_synthesizers);
    std::vector<std::shared_ptr<const function_definition>> collect_candidates(
        const function_signature& signature, const std::vector<example>& rows) const;
private:
    IGetSynthesizers& get_synthesizers_;
};

#define CANDIDATE_COLLECTOR_TEMPLATE template<typename IGetSynthesizers>
#define CANDIDATE_COLLECTOR candidate_collector<IGetSynthesizers>

CANDIDATE_COLLECTOR_TEMPLATE
CANDIDATE_COLLECTOR::candidate_collector(IGetSynthesizers& get_synthesizers)
    : get_synthesizers_(get_synthesizers) {}

CANDIDATE_COLLECTOR_TEMPLATE
std::vector<std::shared_ptr<const function_definition>> CANDIDATE_COLLECTOR::collect_candidates(
    const function_signature& signature, const std::vector<example>& rows) const {
    std::vector<std::shared_ptr<const function_definition>> candidates;
    for (const registered_synthesizer& registered : get_synthesizers_.get_synthesizers()) {
        std::vector<std::shared_ptr<const function_definition>> made =
            registered.synthesize(registered.synthesizer, signature, rows);
        for (std::shared_ptr<const function_definition>& proposed : made)
            candidates.push_back(std::move(proposed));
    }
    return candidates;
}

#undef CANDIDATE_COLLECTOR_TEMPLATE
#undef CANDIDATE_COLLECTOR

#endif
