#ifndef DEFAULT_CONSTANT_SYNTHESIZER_HPP
#define DEFAULT_CONSTANT_SYNTHESIZER_HPP

#include <memory>
#include <vector>
#include "value_objects/example.hpp"
#include "value_objects/function_definition.hpp"
#include "value_objects/function_signature.hpp"
#include "value_objects/term.hpp"

// Proposes a constant when every row gives the same output: a literal that ignores the inputs.
template<typename ICompareValues, typename IMakeLiteral, typename IWriteTerm, typename IMakeDefinition>
struct default_constant_synthesizer {
    default_constant_synthesizer(ICompareValues& compare_values, IMakeLiteral& make_literal, IWriteTerm& write_term,
                         IMakeDefinition& make_definition);
    std::shared_ptr<const function_definition> synthesize(const function_signature& signature,
                                                          const std::vector<example>& rows) const;
private:
    ICompareValues& compare_values_;
    IMakeLiteral& make_literal_;
    IWriteTerm& write_term_;
    IMakeDefinition& make_definition_;
};

#define DEFAULT_CONSTANT_SYNTHESIZER_TEMPLATE                                                                          \
    template<typename ICompareValues, typename IMakeLiteral, typename IWriteTerm, typename IMakeDefinition>
#define DEFAULT_CONSTANT_SYNTHESIZER                                                                                   \
    default_constant_synthesizer<ICompareValues, IMakeLiteral, IWriteTerm, IMakeDefinition>

DEFAULT_CONSTANT_SYNTHESIZER_TEMPLATE
DEFAULT_CONSTANT_SYNTHESIZER::default_constant_synthesizer(ICompareValues& compare_values, IMakeLiteral& make_literal,
                                           IWriteTerm& write_term, IMakeDefinition& make_definition)
    : compare_values_(compare_values)
    , make_literal_(make_literal)
    , write_term_(write_term)
    , make_definition_(make_definition) {}

DEFAULT_CONSTANT_SYNTHESIZER_TEMPLATE
std::shared_ptr<const function_definition> DEFAULT_CONSTANT_SYNTHESIZER::synthesize(const function_signature& signature,
                                                                            const std::vector<example>& rows) const {
    if (rows.empty()) return nullptr;
    for (const example& row : rows)
        if (!compare_values_.compare_values(signature.return_type, row.output, rows.front().output)) return nullptr;
    const term literal{.content = term::call{
        .definition = make_literal_.make_literal(signature.return_type, rows.front().output), .children = {}}};
    return make_definition_.make_definition("constant", write_term_.write_term(signature.parameter_types, literal));
}

#undef DEFAULT_CONSTANT_SYNTHESIZER_TEMPLATE
#undef DEFAULT_CONSTANT_SYNTHESIZER

#endif
