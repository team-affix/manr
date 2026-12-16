#ifndef BOOLEAN_RANDOM_SYNTHESIZER_HPP
#define BOOLEAN_RANDOM_SYNTHESIZER_HPP

#include <cstddef>
#include <limits>
#include <memory>
#include <variant>
#include <vector>
#include "value_objects/columns.hpp"
#include "value_objects/evaluation.hpp"
#include "value_objects/evaluation_failure.hpp"
#include "value_objects/example.hpp"
#include "value_objects/example_columns.hpp"
#include "value_objects/function_definition.hpp"
#include "value_objects/function_signature.hpp"
#include "value_objects/term.hpp"

// How many random trees one data set may try, unless the caller says otherwise.
inline constexpr size_t k_boolean_default_random_terms = 20;

// Proposes every random tree it makes that fits the rows. Any tree has a chance, so any replacement of a cut can be
// proposed: what makes the search reach every model in time, however rarely a tree fits.
template<typename ITransposeExamples, typename IMakeTerm, typename IWriteTerms, typename IMakeDefinition,
         typename IMakeName>
struct boolean_random_synthesizer {
    boolean_random_synthesizer(ITransposeExamples& transpose_examples, IMakeTerm& make_term, IWriteTerms& write_terms,
                               IMakeDefinition& make_definition, IMakeName& make_name,
                               size_t random_terms = k_boolean_default_random_terms);
    std::vector<std::shared_ptr<const function_definition>> synthesize(const function_signature& signature,
                                                                       const std::vector<example>& rows);
private:
    std::vector<bool> evaluate_term(const term& evaluated, const columns& inputs) const;

    ITransposeExamples& transpose_examples_;
    IMakeTerm& make_term_;
    IWriteTerms& write_terms_;
    IMakeDefinition& make_definition_;
    IMakeName& make_name_;
    size_t random_terms_;
};

#define BOOLEAN_RANDOM_SYNTHESIZER_TEMPLATE                                                                          \
    template<typename ITransposeExamples, typename IMakeTerm, typename IWriteTerms, typename IMakeDefinition,        \
             typename IMakeName>
#define BOOLEAN_RANDOM_SYNTHESIZER                                                                                   \
    boolean_random_synthesizer<ITransposeExamples, IMakeTerm, IWriteTerms, IMakeDefinition, IMakeName>

BOOLEAN_RANDOM_SYNTHESIZER_TEMPLATE
BOOLEAN_RANDOM_SYNTHESIZER::boolean_random_synthesizer(ITransposeExamples& transpose_examples, IMakeTerm& make_term,
                                                       IWriteTerms& write_terms, IMakeDefinition& make_definition,
                                                       IMakeName& make_name, size_t random_terms)
    : transpose_examples_(transpose_examples)
    , make_term_(make_term)
    , write_terms_(write_terms)
    , make_definition_(make_definition)
    , make_name_(make_name)
    , random_terms_(random_terms) {}

BOOLEAN_RANDOM_SYNTHESIZER_TEMPLATE
std::vector<std::shared_ptr<const function_definition>> BOOLEAN_RANDOM_SYNTHESIZER::synthesize(
    const function_signature& signature, const std::vector<example>& rows) {
    std::vector<std::shared_ptr<const function_definition>> proposed;
    const example_columns seen = transpose_examples_.transpose_examples(rows);
    for (size_t made = 0; made < random_terms_; ++made) {
        const term tried = make_term_.make_term(signature.parameter_count);
        bool fits = true;
        try {
            fits = evaluate_term(tried, seen.inputs) == seen.output;
        } catch (const evaluation_failure&) {
            fits = false;
        }
        if (!fits) continue;
        proposed.push_back(make_definition_.make_definition(
            make_name_.make_name(), write_terms_.write_terms(signature.parameter_count, {tried})));
    }
    return proposed;
}

// The bits a tree gives on every row of some inputs.
BOOLEAN_RANDOM_SYNTHESIZER_TEMPLATE
std::vector<bool> BOOLEAN_RANDOM_SYNTHESIZER::evaluate_term(const term& evaluated, const columns& inputs) const {
    const term::param* const param = std::get_if<term::param>(&evaluated.content);
    if (param != nullptr) return inputs.bits[param->index];
    const term::call& call = std::get<term::call>(evaluated.content);
    columns arguments{.row_count = inputs.row_count, .bits = {}};
    for (const term& child : call.children)
        arguments.bits.push_back(evaluate_term(child, inputs));
    record scratch{.outputs = {}, .steps = 0, .evaluations = {}};
    size_t remaining_steps = std::numeric_limits<size_t>::max();
    return call.definition->callable(scratch, remaining_steps, arguments);
}

#undef BOOLEAN_RANDOM_SYNTHESIZER_TEMPLATE
#undef BOOLEAN_RANDOM_SYNTHESIZER

#endif
