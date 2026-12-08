#ifndef ENUMERATING_SYNTHESIZER_HPP
#define ENUMERATING_SYNTHESIZER_HPP

#include <any>
#include <memory>
#include <typeindex>
#include <variant>
#include <vector>
#include "value_objects/banked_term.hpp"
#include "value_objects/example.hpp"
#include "value_objects/function_definition.hpp"
#include "value_objects/function_signature.hpp"
#include "value_objects/type.hpp"

// Proposes the smallest enumerated term over the rows' inputs that gives every row's output.
template<typename IEnumerateTerms, typename ICompareValues, typename IWriteTerm, typename IMakeDefinition>
struct enumerating_synthesizer {
    enumerating_synthesizer(IEnumerateTerms& enumerate_terms, ICompareValues& compare_values, IWriteTerm& write_term,
                            IMakeDefinition& make_definition);
    std::shared_ptr<const function_definition> synthesize(const function_signature& signature,
                                                          const std::vector<example>& rows) const;
private:
    IEnumerateTerms& enumerate_terms_;
    ICompareValues& compare_values_;
    IWriteTerm& write_term_;
    IMakeDefinition& make_definition_;
};

#define ENUMERATING_SYNTHESIZER_TEMPLATE                                                                            \
    template<typename IEnumerateTerms, typename ICompareValues, typename IWriteTerm, typename IMakeDefinition>
#define ENUMERATING_SYNTHESIZER enumerating_synthesizer<IEnumerateTerms, ICompareValues, IWriteTerm, IMakeDefinition>

ENUMERATING_SYNTHESIZER_TEMPLATE
ENUMERATING_SYNTHESIZER::enumerating_synthesizer(IEnumerateTerms& enumerate_terms, ICompareValues& compare_values,
                                                 IWriteTerm& write_term, IMakeDefinition& make_definition)
    : enumerate_terms_(enumerate_terms)
    , compare_values_(compare_values)
    , write_term_(write_term)
    , make_definition_(make_definition) {}

ENUMERATING_SYNTHESIZER_TEMPLATE
std::shared_ptr<const function_definition> ENUMERATING_SYNTHESIZER::synthesize(
    const function_signature& signature, const std::vector<example>& rows) const {
    const bool comparable = std::holds_alternative<std::type_index>(signature.return_type->content);
    if (rows.empty() || !comparable) return nullptr;
    std::vector<std::vector<std::any>> inputs;
    for (const example& row : rows)
        inputs.push_back(row.inputs);
    for (const banked_term& kept : enumerate_terms_.enumerate_terms(signature.parameter_types, inputs)) {
        if (kept.value_type != signature.return_type) continue;
        bool gives_outputs = true;
        for (size_t row = 0; row < rows.size() && gives_outputs; ++row)
            gives_outputs = compare_values_.compare_values(signature.return_type, kept.values[row], rows[row].output);
        if (!gives_outputs) continue;
        return make_definition_.make_definition("enumerated",
                                                write_term_.write_term(signature.parameter_types, kept.built));
    }
    return nullptr;
}

#undef ENUMERATING_SYNTHESIZER_TEMPLATE
#undef ENUMERATING_SYNTHESIZER

#endif
