#ifndef BOOLEAN_TABLED_HELPER_SYNTHESIZER_HPP
#define BOOLEAN_TABLED_HELPER_SYNTHESIZER_HPP

#include <algorithm>
#include <cstddef>
#include <limits>
#include <memory>
#include <optional>
#include <vector>
#include "value_objects/columns.hpp"
#include "value_objects/evaluation.hpp"
#include "value_objects/evaluation_failure.hpp"
#include "value_objects/example.hpp"
#include "value_objects/example_columns.hpp"
#include "value_objects/function_definition.hpp"
#include "value_objects/function_signature.hpp"
#include "value_objects/term.hpp"
#include "debug_assert.hpp"

// How many ways of wiring inputs to helpers one data set may try, unless the caller says otherwise.
inline constexpr size_t k_boolean_default_max_tabled_wirings = 2000;
// The most params a helper may have for its truth table to be made, unless the caller says otherwise: a table holds
// two to the power of that many bits.
inline constexpr size_t k_boolean_default_max_tabled_params = 12;

// Proposes every call of a helper the model already has that fits the rows: each helper of the vocabulary, fewest
// params first in vocabulary order, on every way of wiring the inputs to its params, an input used for several params
// allowed. This is how a helper found in one place is reused in another, however large it is. Stops once it has
// tried as many wirings as it may. A helper of few enough params, whose table is smaller than the rows it would
// otherwise be called on, is called once, on every setting of them, into a truth table, and each wiring is then
// fitted by looking up each row's wired inputs there, stopping at the first row it gets wrong; any other helper, or one
// whose table cannot be made, is called on all the rows at once for each wiring instead. Either way the same wirings
// fit, since a helper gives each row what that row's arguments make it give, whatever the other rows.
template<typename ITransposeExamples, typename IGetDefinitions, typename IWriteTerms, typename IMakeDefinition,
         typename IMakeName>
struct boolean_tabled_helper_synthesizer {
    boolean_tabled_helper_synthesizer(ITransposeExamples& transpose_examples, IGetDefinitions& get_definitions,
                                      IWriteTerms& write_terms, IMakeDefinition& make_definition,
                                      IMakeName& make_name,
                                      size_t max_tabled_wirings = k_boolean_default_max_tabled_wirings,
                                      size_t max_tabled_params = k_boolean_default_max_tabled_params);
    std::vector<std::shared_ptr<const function_definition>> synthesize(const function_signature& signature,
                                                                       const std::vector<example>& rows);
private:
    std::optional<std::vector<bool>> make_table(const function_definition& helper, size_t called_rows) const;
    static bool fit_table(const std::vector<bool>& table, const std::vector<size_t>& wiring,
                          const std::vector<example>& rows);
    static bool fit_calls(const function_definition& helper, const std::vector<size_t>& wiring,
                          const example_columns& seen);
    ITransposeExamples& transpose_examples_;
    IGetDefinitions& get_definitions_;
    IWriteTerms& write_terms_;
    IMakeDefinition& make_definition_;
    IMakeName& make_name_;
    size_t max_tabled_wirings_;
    size_t max_tabled_params_;
};

#define BOOLEAN_TABLED_HELPER_SYNTHESIZER_TEMPLATE                                                                   \
    template<typename ITransposeExamples, typename IGetDefinitions, typename IWriteTerms, typename IMakeDefinition,  \
             typename IMakeName>
#define BOOLEAN_TABLED_HELPER_SYNTHESIZER                                                                            \
    boolean_tabled_helper_synthesizer<ITransposeExamples, IGetDefinitions, IWriteTerms, IMakeDefinition, IMakeName>

BOOLEAN_TABLED_HELPER_SYNTHESIZER_TEMPLATE
BOOLEAN_TABLED_HELPER_SYNTHESIZER::boolean_tabled_helper_synthesizer(ITransposeExamples& transpose_examples,
                                                                     IGetDefinitions& get_definitions,
                                                                     IWriteTerms& write_terms,
                                                                     IMakeDefinition& make_definition,
                                                                     IMakeName& make_name, size_t max_tabled_wirings,
                                                                     size_t max_tabled_params)
    : transpose_examples_(transpose_examples)
    , get_definitions_(get_definitions)
    , write_terms_(write_terms)
    , make_definition_(make_definition)
    , make_name_(make_name)
    , max_tabled_wirings_(max_tabled_wirings)
    , max_tabled_params_(max_tabled_params) {}

BOOLEAN_TABLED_HELPER_SYNTHESIZER_TEMPLATE
std::vector<std::shared_ptr<const function_definition>> BOOLEAN_TABLED_HELPER_SYNTHESIZER::synthesize(
    const function_signature& signature, const std::vector<example>& rows) {
    const std::vector<std::shared_ptr<const function_definition>>& vocabulary = get_definitions_.get_definitions();
    size_t most_params = 0;
    for (const std::shared_ptr<const function_definition>& definition : vocabulary)
        if (definition->expression != nullptr) most_params = std::max(most_params, definition->parameter_count);
    std::vector<const std::shared_ptr<const function_definition>*> helpers;
    for (size_t params = 1; params <= most_params; ++params)
        for (const std::shared_ptr<const function_definition>& definition : vocabulary)
            if (definition->expression != nullptr && definition->parameter_count == params)
                helpers.push_back(&definition);
    std::vector<std::shared_ptr<const function_definition>> proposed;
    std::optional<example_columns> seen;
    size_t tries = 0;
    const size_t input_count = signature.parameter_count;
    for (const std::shared_ptr<const function_definition>* const helper : helpers) {
        if (input_count == 0) break;
        if (tries >= max_tabled_wirings_) break;
        // The rows it would be called on otherwise: every row, for each wiring it may still try.
        size_t wirings_left = max_tabled_wirings_ - tries;
        size_t wiring_count = 1;
        for (size_t param = 0; param < (*helper)->parameter_count && wiring_count < wirings_left; ++param)
            wiring_count *= input_count;
        wirings_left = std::min(wirings_left, wiring_count);
        const std::optional<std::vector<bool>> table = make_table(**helper, rows.size() * wirings_left);
        const bool transposing = !table.has_value() && !seen.has_value();
        if (transposing) seen = transpose_examples_.transpose_examples(rows);
        std::vector<size_t> wiring((*helper)->parameter_count, 0);
        for (bool more = true; more && tries < max_tabled_wirings_; ++tries) {
            const bool fits =
                table.has_value() ? fit_table(table.value(), wiring, rows) : fit_calls(**helper, wiring, seen.value());
            if (fits) {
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

// The helper's output on every setting of its params, at the index whose bit `p` is param `p`, from one call on all
// the settings at once; nothing when it has too many params (or more than a size's bits), more settings than the rows
// it would otherwise be called on, the call is abandoned or it does not give one bit per setting.
BOOLEAN_TABLED_HELPER_SYNTHESIZER_TEMPLATE
std::optional<std::vector<bool>> BOOLEAN_TABLED_HELPER_SYNTHESIZER::make_table(
    const function_definition& helper, size_t called_rows) const {
    const size_t param_count = helper.parameter_count;
    const bool too_many = param_count > max_tabled_params_ || param_count >= std::numeric_limits<size_t>::digits;
    if (too_many) return std::nullopt;
    const size_t setting_count = size_t{1} << param_count;
    if (setting_count > called_rows) return std::nullopt;
    columns settings{.row_count = setting_count, .bits = std::vector<std::vector<bool>>(param_count)};
    for (size_t param = 0; param < param_count; ++param) {
        settings.bits[param].resize(setting_count);
        for (size_t setting = 0; setting < setting_count; ++setting)
            settings.bits[param][setting] = ((setting >> param) & 1) == 1;
    }
    record scratch{.outputs = {}, .steps = 0, .evaluations = {}};
    size_t remaining_steps = std::numeric_limits<size_t>::max();
    std::vector<bool> table;
    try {
        table = helper.callable(scratch, remaining_steps, settings);
    } catch (const evaluation_failure&) {
        return std::nullopt;
    }
    if (table.size() != setting_count) return std::nullopt;
    return table;
}

// Whether the helper's table, its params wired to these inputs, gives every row's output: each row looks up the
// setting its wired inputs make, and the first it gets wrong ends the look.
BOOLEAN_TABLED_HELPER_SYNTHESIZER_TEMPLATE
bool BOOLEAN_TABLED_HELPER_SYNTHESIZER::fit_table(const std::vector<bool>& table, const std::vector<size_t>& wiring,
                                                  const std::vector<example>& rows) {
    for (const example& row : rows) {
        DEBUG_ASSERT(wiring.empty() || *std::max_element(wiring.begin(), wiring.end()) < row.inputs.size());
        size_t setting = 0;
        for (size_t param = 0; param < wiring.size(); ++param)
            if (row.inputs[wiring[param]]) setting |= size_t{1} << param;
        if (table[setting] != row.output) return false;
    }
    return true;
}

// Whether the helper, its params wired to these inputs, gives every row's output, called on all the rows at once.
BOOLEAN_TABLED_HELPER_SYNTHESIZER_TEMPLATE
bool BOOLEAN_TABLED_HELPER_SYNTHESIZER::fit_calls(const function_definition& helper, const std::vector<size_t>& wiring,
                                                  const example_columns& seen) {
    // With no rows there may be no input columns either: each param then gets an empty one.
    const bool empty = seen.inputs.row_count == 0;
    columns arguments{.row_count = seen.inputs.row_count, .bits = {}};
    for (const size_t input : wiring)
        arguments.bits.push_back(empty ? std::vector<bool>{} : seen.inputs.bits[input]);
    record scratch{.outputs = {}, .steps = 0, .evaluations = {}};
    size_t remaining_steps = std::numeric_limits<size_t>::max();
    try {
        return helper.callable(scratch, remaining_steps, arguments) == seen.output;
    } catch (const evaluation_failure&) {
        return false;
    }
}

#undef BOOLEAN_TABLED_HELPER_SYNTHESIZER_TEMPLATE
#undef BOOLEAN_TABLED_HELPER_SYNTHESIZER

#endif
