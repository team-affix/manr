#ifndef BOOLEAN_HELPER_SYNTHESIZER_HPP
#define BOOLEAN_HELPER_SYNTHESIZER_HPP

#include <algorithm>
#include <cstddef>
#include <limits>
#include <memory>
#include <vector>
#include "value_objects/columns.hpp"
#include "value_objects/evaluation.hpp"
#include "value_objects/evaluation_failure.hpp"
#include "value_objects/example.hpp"
#include "value_objects/example_columns.hpp"
#include "value_objects/function_definition.hpp"
#include "value_objects/function_signature.hpp"
#include "value_objects/term.hpp"

// How many ways of wiring inputs to helpers one data set may try, unless the caller says otherwise.
inline constexpr size_t k_boolean_default_max_wirings = 2000;

// Proposes every call of a helper the model already has that fits the rows: each helper of the vocabulary, fewest
// params first in vocabulary order, on every way of wiring the inputs to its params, an input used for several params
// allowed. This is how a helper found in one place is reused in another, however large it is. Stops once it has
// tried as many wirings as it may.
template<typename ITransposeExamples, typename IGetDefinitions, typename IWriteTerms, typename IMakeDefinition,
         typename IMakeName>
struct boolean_helper_synthesizer {
    boolean_helper_synthesizer(ITransposeExamples& transpose_examples, IGetDefinitions& get_definitions,
                               IWriteTerms& write_terms, IMakeDefinition& make_definition, IMakeName& make_name,
                               size_t max_wirings = k_boolean_default_max_wirings);
    std::vector<std::shared_ptr<const function_definition>> synthesize(const function_signature& signature,
                                                                       const std::vector<example>& rows);
private:
    bool fit_wiring(const function_definition& helper, const std::vector<size_t>& wiring,
                    const example_columns& seen) const;

    ITransposeExamples& transpose_examples_;
    IGetDefinitions& get_definitions_;
    IWriteTerms& write_terms_;
    IMakeDefinition& make_definition_;
    IMakeName& make_name_;
    size_t max_wirings_;
};

#define BOOLEAN_HELPER_SYNTHESIZER_TEMPLATE                                                                          \
    template<typename ITransposeExamples, typename IGetDefinitions, typename IWriteTerms, typename IMakeDefinition,  \
             typename IMakeName>
#define BOOLEAN_HELPER_SYNTHESIZER                                                                                   \
    boolean_helper_synthesizer<ITransposeExamples, IGetDefinitions, IWriteTerms, IMakeDefinition, IMakeName>

BOOLEAN_HELPER_SYNTHESIZER_TEMPLATE
BOOLEAN_HELPER_SYNTHESIZER::boolean_helper_synthesizer(ITransposeExamples& transpose_examples,
                                                       IGetDefinitions& get_definitions, IWriteTerms& write_terms,
                                                       IMakeDefinition& make_definition, IMakeName& make_name,
                                                       size_t max_wirings)
    : transpose_examples_(transpose_examples)
    , get_definitions_(get_definitions)
    , write_terms_(write_terms)
    , make_definition_(make_definition)
    , make_name_(make_name)
    , max_wirings_(max_wirings) {}

BOOLEAN_HELPER_SYNTHESIZER_TEMPLATE
std::vector<std::shared_ptr<const function_definition>> BOOLEAN_HELPER_SYNTHESIZER::synthesize(
    const function_signature& signature, const std::vector<example>& rows) {
    const std::vector<std::shared_ptr<const function_definition>>& vocabulary = get_definitions_.get_definitions();
    const example_columns seen = transpose_examples_.transpose_examples(rows);
    size_t most_params = 0;
    for (const std::shared_ptr<const function_definition>& definition : vocabulary)
        if (definition->expression != nullptr) most_params = std::max(most_params, definition->parameter_count);
    std::vector<const std::shared_ptr<const function_definition>*> helpers;
    for (size_t params = 1; params <= most_params; ++params)
        for (const std::shared_ptr<const function_definition>& definition : vocabulary)
            if (definition->expression != nullptr && definition->parameter_count == params)
                helpers.push_back(&definition);
    std::vector<std::shared_ptr<const function_definition>> proposed;
    size_t tries = 0;
    const size_t input_count = signature.parameter_count;
    for (const std::shared_ptr<const function_definition>* const helper : helpers) {
        if (input_count == 0) break;
        std::vector<size_t> wiring((*helper)->parameter_count, 0);
        for (bool more = true; more && tries < max_wirings_; ++tries) {
            if (fit_wiring(**helper, wiring, seen)) {
                std::vector<term> children;
                for (const size_t input : wiring)
                    children.push_back(term{.content = term::param{.index = input}});
                const term call{.content = term::call{.definition = *helper, .children = std::move(children)}};
                proposed.push_back(make_definition_.make_definition(make_name_.make_name(),
                                                                    write_terms_.write_terms(input_count, {call})));
            }
            // The next wiring, counting in base `input_count`; past the last, none is left.
            size_t place = 0;
            while (place < wiring.size() && ++wiring[place] == input_count)
                wiring[place++] = 0;
            more = place < wiring.size();
        }
    }
    return proposed;
}

// Whether the helper, its params wired to these inputs, gives every row's output, all the rows at once.
BOOLEAN_HELPER_SYNTHESIZER_TEMPLATE
bool BOOLEAN_HELPER_SYNTHESIZER::fit_wiring(const function_definition& helper, const std::vector<size_t>& wiring,
                                            const example_columns& seen) const {
    columns arguments{.row_count = seen.inputs.row_count, .bits = {}};
    for (const size_t input : wiring)
        arguments.bits.push_back(seen.inputs.bits[input]);
    record scratch{.outputs = {}, .steps = 0, .evaluations = {}};
    size_t remaining_steps = std::numeric_limits<size_t>::max();
    try {
        return helper.callable(scratch, remaining_steps, arguments) == seen.output;
    } catch (const evaluation_failure&) {
        return false;
    }
}

#undef BOOLEAN_HELPER_SYNTHESIZER_TEMPLATE
#undef BOOLEAN_HELPER_SYNTHESIZER

#endif
