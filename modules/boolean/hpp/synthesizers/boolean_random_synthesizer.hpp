#ifndef BOOLEAN_RANDOM_SYNTHESIZER_HPP
#define BOOLEAN_RANDOM_SYNTHESIZER_HPP

#include <cstddef>
#include <memory>
#include <utility>
#include <vector>
#include "value_objects/evaluation_failure.hpp"
#include "value_objects/example.hpp"
#include "value_objects/expression.hpp"
#include "value_objects/function_definition.hpp"
#include "value_objects/function_signature.hpp"
#include "value_objects/term.hpp"

// How many random trees one data set may try, unless the caller says otherwise.
inline constexpr size_t k_boolean_default_random_terms = 20;

// Proposes every random tree it makes that fits the rows. Any tree has a chance, so any replacement of a cut can be
// proposed: what makes the search reach every model in time, however rarely a tree fits. Each tree is written, then
// evaluated plainly, keeping no record, one row at a time, and dropped at the first row it gets wrong or fails on, so
// a tree that does not fit, as nearly every one does not, costs a few rows however many there are.
template<typename IMakeTerm, typename IWriteTerms, typename IEvaluatePlainly, typename IMakeDefinition,
         typename IMakeName>
struct boolean_random_synthesizer {
    boolean_random_synthesizer(IMakeTerm& make_term, IWriteTerms& write_terms, IEvaluatePlainly& evaluate_plainly,
                               IMakeDefinition& make_definition, IMakeName& make_name,
                               size_t random_terms = k_boolean_default_random_terms);
    std::vector<std::shared_ptr<const function_definition>> synthesize(const function_signature& signature,
                                                                       const std::vector<example>& rows);
private:
    bool fit_rows(const expression& written, const std::vector<example>& rows) const;

    IMakeTerm& make_term_;
    IWriteTerms& write_terms_;
    IEvaluatePlainly& evaluate_plainly_;
    IMakeDefinition& make_definition_;
    IMakeName& make_name_;
    size_t random_terms_;
};

#define BOOLEAN_RANDOM_SYNTHESIZER_TEMPLATE                                                                          \
    template<typename IMakeTerm, typename IWriteTerms, typename IEvaluatePlainly, typename IMakeDefinition,          \
             typename IMakeName>
#define BOOLEAN_RANDOM_SYNTHESIZER                                                                                   \
    boolean_random_synthesizer<IMakeTerm, IWriteTerms, IEvaluatePlainly, IMakeDefinition, IMakeName>

BOOLEAN_RANDOM_SYNTHESIZER_TEMPLATE
BOOLEAN_RANDOM_SYNTHESIZER::boolean_random_synthesizer(IMakeTerm& make_term, IWriteTerms& write_terms,
                                                       IEvaluatePlainly& evaluate_plainly,
                                                       IMakeDefinition& make_definition, IMakeName& make_name,
                                                       size_t random_terms)
    : make_term_(make_term)
    , write_terms_(write_terms)
    , evaluate_plainly_(evaluate_plainly)
    , make_definition_(make_definition)
    , make_name_(make_name)
    , random_terms_(random_terms) {}

BOOLEAN_RANDOM_SYNTHESIZER_TEMPLATE
std::vector<std::shared_ptr<const function_definition>> BOOLEAN_RANDOM_SYNTHESIZER::synthesize(
    const function_signature& signature, const std::vector<example>& rows) {
    std::vector<std::shared_ptr<const function_definition>> proposed;
    for (size_t made = 0; made < random_terms_; ++made) {
        const term tried = make_term_.make_term(signature.parameter_count);
        std::shared_ptr<expression> written = write_terms_.write_terms(signature.parameter_count, {tried});
        if (!fit_rows(*written, rows)) continue;
        proposed.push_back(make_definition_.make_definition(make_name_.make_name(), std::move(written)));
    }
    return proposed;
}

// Whether a written tree gives every row's output, evaluated plainly one row at a time, stopping at the first it gets
// wrong or fails to evaluate on.
BOOLEAN_RANDOM_SYNTHESIZER_TEMPLATE
bool BOOLEAN_RANDOM_SYNTHESIZER::fit_rows(const expression& written, const std::vector<example>& rows) const {
    try {
        for (const example& row : rows) {
            const std::vector<bool> given = evaluate_plainly_.evaluate(written, row.inputs);
            const bool right = given.size() == 1 && given.front() == row.output;
            if (!right) return false;
        }
    } catch (const evaluation_failure&) {
        return false;
    }
    return true;
}

#undef BOOLEAN_RANDOM_SYNTHESIZER_TEMPLATE
#undef BOOLEAN_RANDOM_SYNTHESIZER

#endif
