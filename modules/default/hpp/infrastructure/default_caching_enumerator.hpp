#ifndef DEFAULT_CACHING_ENUMERATOR_HPP
#define DEFAULT_CACHING_ENUMERATOR_HPP

#include <any>
#include <cstdint>
#include <memory>
#include <string>
#include <utility>
#include <vector>
#include "value_objects/default_banked_term.hpp"
#include "value_objects/type.hpp"

// Enumerates the terms over a set of inputs once while they are cached: the same parameter types and input rows, met
// again, get the terms enumerated the first time. Every synthesizer that reads the bank shares it, and holds the
// terms it reads while the cache drops them.
template<typename IEnumerateTerms, typename IPrintValue, typename IFindCached, typename IInsertCached>
struct default_caching_enumerator {
    default_caching_enumerator(IEnumerateTerms& enumerate_terms, IPrintValue& print_value, IFindCached& find_cached,
                       IInsertCached& insert_cached);
    std::shared_ptr<const std::vector<default_banked_term>> enumerate_terms(const std::vector<const type*>& parameter_types,
                                                                     const std::vector<std::vector<std::any>>& inputs)
        const;
private:
    IEnumerateTerms& enumerate_terms_;
    IPrintValue& print_value_;
    IFindCached& find_cached_;
    IInsertCached& insert_cached_;
};

#define DEFAULT_CACHING_ENUMERATOR_TEMPLATE                                                                            \
    template<typename IEnumerateTerms, typename IPrintValue, typename IFindCached, typename IInsertCached>
#define DEFAULT_CACHING_ENUMERATOR default_caching_enumerator<IEnumerateTerms, IPrintValue, IFindCached, IInsertCached>

DEFAULT_CACHING_ENUMERATOR_TEMPLATE
DEFAULT_CACHING_ENUMERATOR::default_caching_enumerator(IEnumerateTerms& enumerate_terms, IPrintValue& print_value,
                                       IFindCached& find_cached, IInsertCached& insert_cached)
    : enumerate_terms_(enumerate_terms)
    , print_value_(print_value)
    , find_cached_(find_cached)
    , insert_cached_(insert_cached) {}

DEFAULT_CACHING_ENUMERATOR_TEMPLATE
std::shared_ptr<const std::vector<default_banked_term>> DEFAULT_CACHING_ENUMERATOR::enumerate_terms(
    const std::vector<const type*>& parameter_types, const std::vector<std::vector<std::any>>& inputs) const {
    std::string key;
    for (const type* const parameter_type : parameter_types)
        key += std::to_string(reinterpret_cast<std::uintptr_t>(parameter_type)) + ",";
    for (const std::vector<std::any>& row : inputs) {
        key += "\x1e";
        for (size_t index = 0; index < parameter_types.size(); ++index)
            key += print_value_.print_value(parameter_types[index], row[index]) + "\x1f";
    }
    const std::shared_ptr<const std::vector<default_banked_term>> cached = find_cached_.find(key);
    if (cached != nullptr) return cached;
    const std::shared_ptr<const std::vector<default_banked_term>> enumerated = enumerate_terms_.enumerate_terms(parameter_types, inputs);
    insert_cached_.insert(std::move(key), enumerated);
    return enumerated;
}

#undef DEFAULT_CACHING_ENUMERATOR_TEMPLATE
#undef DEFAULT_CACHING_ENUMERATOR

#endif
