#ifndef BOOLEAN_TABLED_HELPER_SYNTHESIZER_HPP
#define BOOLEAN_TABLED_HELPER_SYNTHESIZER_HPP

#include <algorithm>
#include <cstddef>
#include <limits>
#include <memory>
#include <optional>
#include <vector>
#include "value_objects/bit_column.hpp"
#include "value_objects/columns.hpp"
#include "value_objects/evaluation.hpp"
#include "value_objects/evaluation_failure.hpp"
#include "value_objects/example.hpp"
#include "value_objects/expression.hpp"
#include "value_objects/function_definition.hpp"
#include "value_objects/function_signature.hpp"
#include "value_objects/term.hpp"
#include "debug_assert.hpp"

// How many ways of wiring inputs to one helper one data set may try, unless the caller says otherwise.
inline constexpr size_t k_boolean_default_max_tabled_wirings = 50;
// The most params a helper may have for its truth table to be made, unless the caller says otherwise: a table holds
// two to the power of that many bits.
inline constexpr size_t k_boolean_default_max_tabled_params = 12;

// Proposes every call of a helper the model already has that fits the rows: each helper of the vocabulary, fewest
// params first in vocabulary order, on the ways of wiring the inputs to its params that the wiring drawer lists, an
// input used for several params allowed: every one of them if there are few enough, else as many as it may try, drawn
// at random, none twice. This is how a helper found in one place is reused in another, however large it is. A helper
// of few enough params, whose table is smaller than the rows it would otherwise be called on, is called once, on every
// setting of them, into a truth table, and each wiring is then fitted by looking up each row's wired inputs there; any
// other helper, or one whose table cannot be made, is evaluated plainly for each wiring, keeping no record, one row at
// a time. Either way the first row a wiring gets wrong ends its fitting, and the same wirings fit, since a helper gives
// each row what that row's arguments make it give, whatever the other rows.
template<typename IGetDefinitions, typename IWriteTerms, typename IEvaluatePlainly, typename IMakeDefinition,
         typename IMakeName, typename IDrawWirings, typename IReadBit>
struct boolean_tabled_helper_synthesizer {
    boolean_tabled_helper_synthesizer(IGetDefinitions& get_definitions, IWriteTerms& write_terms,
                                      IEvaluatePlainly& evaluate_plainly, IMakeDefinition& make_definition,
                                      IMakeName& make_name, IDrawWirings& draw_wirings, IReadBit& read_bit,
                                      size_t max_tabled_wirings = k_boolean_default_max_tabled_wirings,
                                      size_t max_tabled_params = k_boolean_default_max_tabled_params);
    std::vector<std::shared_ptr<const function_definition>> synthesize(const function_signature& signature,
                                                                       const std::vector<example>& rows);
private:
    std::optional<std::vector<bool>> make_table(const function_definition& helper, size_t called_rows) const;
    static bool fit_table(const std::vector<bool>& table, const std::vector<size_t>& wiring,
                          const std::vector<example>& rows);
    bool fit_calls(const function_definition& helper, const std::vector<size_t>& wiring,
                   const std::vector<example>& rows) const;
    IGetDefinitions& get_definitions_;
    IWriteTerms& write_terms_;
    IEvaluatePlainly& evaluate_plainly_;
    IMakeDefinition& make_definition_;
    IMakeName& make_name_;
    IDrawWirings& draw_wirings_;
    IReadBit& read_bit_;
    size_t max_tabled_wirings_;
    size_t max_tabled_params_;
};

#define BOOLEAN_TABLED_HELPER_SYNTHESIZER_TEMPLATE                                                                   \
    template<typename IGetDefinitions, typename IWriteTerms, typename IEvaluatePlainly, typename IMakeDefinition,    \
             typename IMakeName, typename IDrawWirings, typename IReadBit>
#define BOOLEAN_TABLED_HELPER_SYNTHESIZER                                                                            \
    boolean_tabled_helper_synthesizer<IGetDefinitions, IWriteTerms, IEvaluatePlainly, IMakeDefinition, IMakeName,    \
                                      IDrawWirings, IReadBit>

BOOLEAN_TABLED_HELPER_SYNTHESIZER_TEMPLATE
BOOLEAN_TABLED_HELPER_SYNTHESIZER::boolean_tabled_helper_synthesizer(IGetDefinitions& get_definitions,
                                                                     IWriteTerms& write_terms,
                                                                     IEvaluatePlainly& evaluate_plainly,
                                                                     IMakeDefinition& make_definition,
                                                                     IMakeName& make_name, IDrawWirings& draw_wirings,
                                                                     IReadBit& read_bit, size_t max_tabled_wirings,
                                                                     size_t max_tabled_params)
    : get_definitions_(get_definitions)
    , write_terms_(write_terms)
    , evaluate_plainly_(evaluate_plainly)
    , make_definition_(make_definition)
    , make_name_(make_name)
    , draw_wirings_(draw_wirings)
    , read_bit_(read_bit)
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
    const size_t input_count = signature.parameter_count;
    for (const std::shared_ptr<const function_definition>* const helper : helpers) {
        if (input_count == 0) break;
        const std::vector<std::vector<size_t>> wirings =
            draw_wirings_.draw_wirings((*helper)->parameter_count, input_count, max_tabled_wirings_);
        if (wirings.empty()) continue;
        // The rows it would be called on otherwise: every row, for each wiring it tries.
        const std::optional<std::vector<bool>> table = make_table(**helper, rows.size() * wirings.size());
        for (const std::vector<size_t>& wiring : wirings) {
            const bool fits =
                table.has_value() ? fit_table(table.value(), wiring, rows) : fit_calls(**helper, wiring, rows);
            if (!fits) continue;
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
    columns settings{.row_count = setting_count, .bits = {}};
    for (size_t param = 0; param < param_count; ++param) {
        std::vector<bool> setting_bits(setting_count);
        for (size_t setting = 0; setting < setting_count; ++setting)
            setting_bits[setting] = ((setting >> param) & 1) == 1;
        settings.bits.push_back(bit_column::pack(setting_bits));
    }
    record scratch{.outputs = {}, .steps = 0, .evaluations = {}};
    size_t remaining_steps = std::numeric_limits<size_t>::max();
    bit_column given{.row_count = 0, .words = {}};
    try {
        given = helper.callable(scratch, remaining_steps, settings);
    } catch (const evaluation_failure&) {
        return std::nullopt;
    }
    if (given.row_count != setting_count) return std::nullopt;
    std::vector<bool> table(setting_count);
    for (size_t setting = 0; setting < setting_count; ++setting)
        table[setting] = read_bit_.read_bit(given, setting);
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

// Whether the helper, its params wired to these inputs, gives every row's output, evaluated plainly one row at a time,
// stopping at the first it gets wrong or fails to evaluate on.
BOOLEAN_TABLED_HELPER_SYNTHESIZER_TEMPLATE
bool BOOLEAN_TABLED_HELPER_SYNTHESIZER::fit_calls(const function_definition& helper, const std::vector<size_t>& wiring,
                                                  const std::vector<example>& rows) const {
    try {
        for (const example& row : rows) {
            std::vector<bool> arguments;
            for (const size_t input : wiring)
                arguments.push_back(row.inputs[input]);
            const std::vector<bool> given = evaluate_plainly_.evaluate(*helper.expression, arguments);
            const bool right = given.size() == 1 && given.front() == row.output;
            if (!right) return false;
        }
    } catch (const evaluation_failure&) {
        return false;
    }
    return true;
}

#undef BOOLEAN_TABLED_HELPER_SYNTHESIZER_TEMPLATE
#undef BOOLEAN_TABLED_HELPER_SYNTHESIZER

#endif
