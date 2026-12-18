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

// How many ways of wiring inputs to one helper one data set may try, unless the caller says otherwise.
inline constexpr size_t k_boolean_default_max_wirings = 50;

// Proposes every call of a helper the model already has that fits the rows: each helper of the vocabulary, fewest
// params first in vocabulary order, on the ways of wiring the inputs to its params that the wiring drawer lists, an
// input used for several params allowed: every one of them if there are few enough, else as many as it may try, drawn
// at random, none twice. This is how a helper found in one place is reused in another, however large it is.
template<typename ITransposeExamples, typename IGetDefinitions, typename IWriteTerms, typename IMakeDefinition,
         typename IMakeName, typename IDrawWirings>
struct boolean_helper_synthesizer {
    boolean_helper_synthesizer(ITransposeExamples& transpose_examples, IGetDefinitions& get_definitions,
                               IWriteTerms& write_terms, IMakeDefinition& make_definition, IMakeName& make_name,
                               IDrawWirings& draw_wirings, size_t max_wirings = k_boolean_default_max_wirings);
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
    IDrawWirings& draw_wirings_;
    size_t max_wirings_;
};

#define BOOLEAN_HELPER_SYNTHESIZER_TEMPLATE                                                                          \
    template<typename ITransposeExamples, typename IGetDefinitions, typename IWriteTerms, typename IMakeDefinition,  \
             typename IMakeName, typename IDrawWirings>
#define BOOLEAN_HELPER_SYNTHESIZER                                                                                   \
    boolean_helper_synthesizer<ITransposeExamples, IGetDefinitions, IWriteTerms, IMakeDefinition, IMakeName,         \
                               IDrawWirings>

BOOLEAN_HELPER_SYNTHESIZER_TEMPLATE
BOOLEAN_HELPER_SYNTHESIZER::boolean_helper_synthesizer(ITransposeExamples& transpose_examples,
                                                       IGetDefinitions& get_definitions, IWriteTerms& write_terms,
                                                       IMakeDefinition& make_definition, IMakeName& make_name,
                                                       IDrawWirings& draw_wirings, size_t max_wirings)
    : transpose_examples_(transpose_examples)
    , get_definitions_(get_definitions)
    , write_terms_(write_terms)
    , make_definition_(make_definition)
    , make_name_(make_name)
    , draw_wirings_(draw_wirings)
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
    const size_t input_count = signature.parameter_count;
    for (const std::shared_ptr<const function_definition>* const helper : helpers) {
        if (input_count == 0) break;
        const std::vector<std::vector<size_t>> wirings =
            draw_wirings_.draw_wirings((*helper)->parameter_count, input_count, max_wirings_);
        for (const std::vector<size_t>& wiring : wirings) {
            if (!fit_wiring(**helper, wiring, seen)) continue;
            std::vector<term> children;
            for (const size_t input : wiring)
                children.push_back(term{.content = term::param{.index = input}});
            const term call{.content = term::call{.definition = *helper, .children = std::move(children)}};
            proposed.push_back(make_definition_.make_definition(make_name_.make_name(),
                                                                write_terms_.write_terms(input_count, {call})));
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
