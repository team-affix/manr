#ifndef EXAMPLE_DEDUPLICATOR_HPP
#define EXAMPLE_DEDUPLICATOR_HPP

#include <cstddef>
#include <string>
#include <unordered_set>
#include <vector>
#include "value_objects/example.hpp"
#include "value_objects/function_signature.hpp"

// Drops every example whose inputs repeat an earlier one's, keeping the first. Inputs are keyed by their printed
// form, which is equal for equal values. A cut's rows repeat often (a context run many times on the same inputs), and
// a synthesizer needs each input once.
template<typename IPrintValue>
struct example_deduplicator {
    example_deduplicator(IPrintValue& print_value);
    std::vector<example> deduplicate(const function_signature& signature, const std::vector<example>& examples) const;
private:
    IPrintValue& print_value_;
};

#define EXAMPLE_DEDUPLICATOR_TEMPLATE template<typename IPrintValue>
#define EXAMPLE_DEDUPLICATOR example_deduplicator<IPrintValue>

EXAMPLE_DEDUPLICATOR_TEMPLATE
EXAMPLE_DEDUPLICATOR::example_deduplicator(IPrintValue& print_value)
    : print_value_(print_value) {}

EXAMPLE_DEDUPLICATOR_TEMPLATE
std::vector<example> EXAMPLE_DEDUPLICATOR::deduplicate(const function_signature& signature,
                                                       const std::vector<example>& examples) const {
    std::unordered_set<std::string> seen;
    std::vector<example> kept;
    for (const example& candidate : examples) {
        std::string key;
        for (size_t index = 0; index < candidate.inputs.size(); ++index)
            key += print_value_.print_value(signature.parameter_types[index], candidate.inputs[index]) + "\x1f";
        if (!seen.insert(key).second) continue;
        kept.push_back(candidate);
    }
    return kept;
}

#undef EXAMPLE_DEDUPLICATOR_TEMPLATE
#undef EXAMPLE_DEDUPLICATOR

#endif
