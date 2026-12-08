#ifndef CACHING_COLLECTOR_HPP
#define CACHING_COLLECTOR_HPP

#include <cstdint>
#include <memory>
#include <string>
#include <vector>
#include "value_objects/example.hpp"
#include "value_objects/function_definition.hpp"
#include "value_objects/function_signature.hpp"
#include "value_objects/type.hpp"

// Collects candidates for a data set once: the same signature and rows, met again at a later step, get the candidates
// proposed the first time. Sound because every candidate is still fitted by the one rule before it is written.
template<typename ICollectCandidates, typename IPrintValue, typename IFindCached, typename IInsertCached>
struct caching_collector {
    caching_collector(ICollectCandidates& collect_candidates, IPrintValue& print_value, IFindCached& find_cached,
                      IInsertCached& insert_cached);
    std::vector<std::shared_ptr<const function_definition>> collect_candidates(
        const function_signature& signature, const std::vector<example>& rows) const;
private:
    ICollectCandidates& collect_candidates_;
    IPrintValue& print_value_;
    IFindCached& find_cached_;
    IInsertCached& insert_cached_;
};

#define CACHING_COLLECTOR_TEMPLATE                                                                                  \
    template<typename ICollectCandidates, typename IPrintValue, typename IFindCached, typename IInsertCached>
#define CACHING_COLLECTOR caching_collector<ICollectCandidates, IPrintValue, IFindCached, IInsertCached>

CACHING_COLLECTOR_TEMPLATE
CACHING_COLLECTOR::caching_collector(ICollectCandidates& collect_candidates, IPrintValue& print_value,
                                     IFindCached& find_cached, IInsertCached& insert_cached)
    : collect_candidates_(collect_candidates)
    , print_value_(print_value)
    , find_cached_(find_cached)
    , insert_cached_(insert_cached) {}

CACHING_COLLECTOR_TEMPLATE
std::vector<std::shared_ptr<const function_definition>> CACHING_COLLECTOR::collect_candidates(
    const function_signature& signature, const std::vector<example>& rows) const {
    std::string key = std::to_string(reinterpret_cast<std::uintptr_t>(signature.return_type));
    for (const type* const parameter_type : signature.parameter_types)
        key += "," + std::to_string(reinterpret_cast<std::uintptr_t>(parameter_type));
    for (const example& row : rows) {
        key += "\x1e";
        for (size_t index = 0; index < signature.parameter_types.size(); ++index)
            key += print_value_.print_value(signature.parameter_types[index], row.inputs[index]) + "\x1f";
        key += print_value_.print_value(signature.return_type, row.output);
    }
    const auto* const cached = find_cached_.find(key);
    if (cached != nullptr) return *cached;
    std::vector<std::shared_ptr<const function_definition>> candidates =
        collect_candidates_.collect_candidates(signature, rows);
    insert_cached_.insert(std::move(key), candidates);
    return candidates;
}

#undef CACHING_COLLECTOR_TEMPLATE
#undef CACHING_COLLECTOR

#endif
