#ifndef DEFAULT_PROJECTION_SYNTHESIZER_HPP
#define DEFAULT_PROJECTION_SYNTHESIZER_HPP

#include <cstddef>
#include <memory>
#include <vector>
#include "value_objects/example.hpp"
#include "value_objects/function_definition.hpp"
#include "value_objects/function_signature.hpp"
#include "value_objects/term.hpp"

// Proposes a projection when one input, the first such, equals the output in every row: the function returns that
// argument.
template<typename ICompareValues, typename IWriteTerm, typename IMakeDefinition>
struct default_projection_synthesizer {
    default_projection_synthesizer(ICompareValues& compare_values, IWriteTerm& write_term,
                                   IMakeDefinition& make_definition);
    std::shared_ptr<const function_definition> synthesize(const function_signature& signature,
                                                          const std::vector<example>& rows) const;
private:
    ICompareValues& compare_values_;
    IWriteTerm& write_term_;
    IMakeDefinition& make_definition_;
};

#define DEFAULT_PROJECTION_SYNTHESIZER_TEMPLATE                                                                        \
    template<typename ICompareValues, typename IWriteTerm, typename IMakeDefinition>
#define DEFAULT_PROJECTION_SYNTHESIZER default_projection_synthesizer<ICompareValues, IWriteTerm, IMakeDefinition>

DEFAULT_PROJECTION_SYNTHESIZER_TEMPLATE
DEFAULT_PROJECTION_SYNTHESIZER::default_projection_synthesizer(ICompareValues& compare_values, IWriteTerm& write_term,
                                               IMakeDefinition& make_definition)
    : compare_values_(compare_values)
    , write_term_(write_term)
    , make_definition_(make_definition) {}

DEFAULT_PROJECTION_SYNTHESIZER_TEMPLATE
std::shared_ptr<const function_definition> DEFAULT_PROJECTION_SYNTHESIZER::synthesize(
    const function_signature& signature,
                                                                              const std::vector<example>& rows) const {
    if (rows.empty()) return nullptr;
    for (size_t index = 0; index < signature.parameter_types.size(); ++index) {
        if (signature.parameter_types[index] != signature.return_type) continue;
        bool agrees = true;
        for (const example& row : rows)
            agrees = agrees && compare_values_.compare_values(signature.return_type, row.inputs[index], row.output);
        if (!agrees) continue;
        const term projected{.content = term::param{.index = index}};
        return make_definition_.make_definition("projection",
                                                write_term_.write_term(signature.parameter_types, projected));
    }
    return nullptr;
}

#undef DEFAULT_PROJECTION_SYNTHESIZER_TEMPLATE
#undef DEFAULT_PROJECTION_SYNTHESIZER

#endif
