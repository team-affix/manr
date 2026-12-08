#ifndef RECURSION_SYNTHESIZER_HPP
#define RECURSION_SYNTHESIZER_HPP

#include <algorithm>
#include <any>
#include <cstddef>
#include <map>
#include <memory>
#include <optional>
#include <string>
#include <utility>
#include <vector>
#include "value_objects/evaluation.hpp"
#include "value_objects/evaluation_failure.hpp"
#include "value_objects/example.hpp"
#include "value_objects/function_definition.hpp"
#include "value_objects/function_signature.hpp"
#include "value_objects/term.hpp"
#include "value_objects/type.hpp"
#include "value_objects/value_split.hpp"

// The steps one step of a fold may take, unless the caller says otherwise.
inline constexpr size_t k_core_default_steps_per_step = 1000;

// Proposes fold(step, base, x) for a function of one value of a recursive type: the recursion cut. A table on such
// values is redrawn as one step per level, step(fields..., fold(child)...), over the value's split (a tree node's
// integer and subtrees, a list's head and tail, a count and the count one less), and the step is a cut of its own.
// The base is the output of the values that do not split, which must all give one. The step's rows are the inputs it
// is seen to take while the data is folded: a value whose children's outputs are known gives the step its fields and
// those outputs, and its own output when it is a row; a value that is no row takes its output from a step row already
// seen with the same inputs. Rows are read until none is added.
//
// The step is keyed first on all its arguments, then on the fewest that still give one output per key, the
// children's outputs before the fields. On each key it is every candidate the collector proposes on its rows, then
// the table of its rows, a lookup the case laws then reduce like any table; a step on fewer arguments hands them to
// it. It is kept only when folding every row's value gives its output, and a step that only calls another definition
// on its arguments in order is that definition.
template<typename ICollectCandidates, typename ISynthesizeLookup, typename ISplitValue, typename IPrintValue,
         typename ICompareValues, typename IUnwrapDefinition, typename IMakeLiteral, typename IWriteTerm,
         typename IMakeDefinition>
struct recursion_synthesizer {
    recursion_synthesizer(ICollectCandidates& collect_candidates, ISynthesizeLookup& synthesize_lookup,
                          ISplitValue& split_value, IPrintValue& print_value, ICompareValues& compare_values,
                          IUnwrapDefinition& unwrap_definition, IMakeLiteral& make_literal, IWriteTerm& write_term,
                          IMakeDefinition& make_definition,
                          const type* recursive_type, std::vector<const type*> field_types, size_t child_count,
                          std::map<const type*, std::shared_ptr<const function_definition>> folds,
                          size_t steps_per_step = k_core_default_steps_per_step);
    std::shared_ptr<const function_definition> synthesize(const function_signature& signature,
                                                          const std::vector<example>& rows) const;
private:
    using definition_t = std::shared_ptr<const function_definition>;
    // What is known while the data is folded: each row value's output, by its print, and the step rows seen so far,
    // by the print of the arguments they are keyed on.
    struct learning {
        std::map<std::string, std::any> outputs;
        std::map<std::string, example> steps;
        bool conflicting;
    };

    std::vector<std::vector<size_t>> list_keys() const;
    std::optional<std::vector<example>> learn_steps(const function_signature& step_signature,
                                                    const std::vector<example>& rows, const std::any& base,
                                                    const std::vector<size_t>& kept) const;
    std::optional<std::any> learn_value(const function_signature& step_signature, const std::any& base,
                                        const std::vector<size_t>& kept, const std::any& folded,
                                        learning& learned) const;
    bool fold_rows(const definition_t& step, const std::any& base, const function_signature& signature,
                   const std::vector<example>& rows) const;
    std::optional<std::any> fold_value(const function_definition& step, const std::any& base,
                                       const std::any& folded) const;
    definition_t write_step(const function_signature& step_signature, const std::vector<size_t>& kept,
                            const definition_t& inner) const;
    definition_t write_fold(const function_signature& signature, const definition_t& step,
                            const std::any& base) const;

    ICollectCandidates& collect_candidates_;
    ISynthesizeLookup& synthesize_lookup_;
    ISplitValue& split_value_;
    IPrintValue& print_value_;
    ICompareValues& compare_values_;
    IUnwrapDefinition& unwrap_definition_;
    IMakeLiteral& make_literal_;
    IWriteTerm& write_term_;
    IMakeDefinition& make_definition_;
    const type* recursive_type_;
    std::vector<const type*> field_types_;
    size_t child_count_;
    std::map<const type*, definition_t> folds_;
    size_t steps_per_step_;
};

#define RECURSION_SYNTHESIZER_TEMPLATE                                                                              \
    template<typename ICollectCandidates, typename ISynthesizeLookup, typename ISplitValue, typename IPrintValue,   \
             typename ICompareValues, typename IUnwrapDefinition, typename IMakeLiteral, typename IWriteTerm,       \
             typename IMakeDefinition>
#define RECURSION_SYNTHESIZER                                                                                       \
    recursion_synthesizer<ICollectCandidates, ISynthesizeLookup, ISplitValue, IPrintValue, ICompareValues,          \
                          IUnwrapDefinition, IMakeLiteral, IWriteTerm, IMakeDefinition>

RECURSION_SYNTHESIZER_TEMPLATE
RECURSION_SYNTHESIZER::recursion_synthesizer(ICollectCandidates& collect_candidates,
                                             ISynthesizeLookup& synthesize_lookup, ISplitValue& split_value,
                                             IPrintValue& print_value, ICompareValues& compare_values,
                                             IUnwrapDefinition& unwrap_definition, IMakeLiteral& make_literal,
                                             IWriteTerm& write_term,
                                             IMakeDefinition& make_definition, const type* recursive_type,
                                             std::vector<const type*> field_types, size_t child_count,
                                             std::map<const type*, definition_t> folds, size_t steps_per_step)
    : collect_candidates_(collect_candidates)
    , synthesize_lookup_(synthesize_lookup)
    , split_value_(split_value)
    , print_value_(print_value)
    , compare_values_(compare_values)
    , unwrap_definition_(unwrap_definition)
    , make_literal_(make_literal)
    , write_term_(write_term)
    , make_definition_(make_definition)
    , recursive_type_(recursive_type)
    , field_types_(std::move(field_types))
    , child_count_(child_count)
    , folds_(std::move(folds))
    , steps_per_step_(steps_per_step) {}

RECURSION_SYNTHESIZER_TEMPLATE
std::shared_ptr<const function_definition> RECURSION_SYNTHESIZER::synthesize(const function_signature& signature,
                                                                             const std::vector<example>& rows) const {
    const bool of_one_value =
        signature.parameter_types.size() == 1 && signature.parameter_types.front() == recursive_type_;
    if (!of_one_value || !folds_.contains(signature.return_type)) return nullptr;
    std::optional<std::any> base;
    for (const example& row : rows) {
        if (split_value_.split_value(row.inputs.front()).has_value()) continue;
        if (base.has_value() && !compare_values_.compare_values(signature.return_type, base.value(), row.output))
            return nullptr;
        base = row.output;
    }
    if (!base.has_value()) return nullptr;
    function_signature step_signature{.parameter_types = field_types_, .return_type = signature.return_type};
    for (size_t child = 0; child < child_count_; ++child)
        step_signature.parameter_types.push_back(signature.return_type);
    for (const std::vector<size_t>& kept : list_keys()) {
        const std::optional<std::vector<example>> step_rows = learn_steps(step_signature, rows, base.value(), kept);
        if (!step_rows.has_value() || step_rows.value().empty()) continue;
        function_signature kept_signature{.parameter_types = {}, .return_type = signature.return_type};
        for (const size_t argument : kept)
            kept_signature.parameter_types.push_back(step_signature.parameter_types[argument]);
        std::vector<definition_t> inners = collect_candidates_.collect_candidates(kept_signature, step_rows.value());
        const definition_t table = synthesize_lookup_.synthesize(kept_signature, step_rows.value());
        if (table != nullptr) inners.push_back(table);
        const bool keeps_all = kept.size() == step_signature.parameter_types.size();
        for (const definition_t& inner : inners) {
            const definition_t step = keeps_all ? inner : write_step(step_signature, kept, inner);
            if (fold_rows(step, base.value(), signature, rows)) return write_fold(signature, step, base.value());
        }
    }
    return nullptr;
}

// Every key, as the step arguments it keeps: all of them first, then the fewest, and of as many those with the fewest
// fields, the children's outputs before the fields.
RECURSION_SYNTHESIZER_TEMPLATE
std::vector<std::vector<size_t>> RECURSION_SYNTHESIZER::list_keys() const {
    const size_t argument_count = field_types_.size() + child_count_;
    std::vector<size_t> order;
    for (size_t child = 0; child < child_count_; ++child)
        order.push_back(field_types_.size() + child);
    for (size_t field = 0; field < field_types_.size(); ++field)
        order.push_back(field);
    std::vector<size_t> all;
    for (size_t argument = 0; argument < argument_count; ++argument)
        all.push_back(argument);
    std::vector<std::vector<size_t>> keys{all};
    for (size_t kept_count = 1; kept_count < argument_count; ++kept_count)
        for (size_t field_count = 0; field_count <= kept_count; ++field_count)
            for (size_t chosen = 1; chosen < (size_t(1) << argument_count); ++chosen) {
                std::vector<size_t> kept;
                size_t fields = 0;
                for (size_t position = 0; position < argument_count; ++position) {
                    if ((chosen >> position & 1) == 0) continue;
                    kept.push_back(order[position]);
                    fields += order[position] < field_types_.size() ? 1 : 0;
                }
                if (kept.size() != kept_count || fields != field_count) continue;
                std::sort(kept.begin(), kept.end());
                keys.push_back(kept);
            }
    return keys;
}

// The step rows seen while every row's value is folded, keyed on the kept arguments and read until none is added;
// nothing when two give one key two outputs.
RECURSION_SYNTHESIZER_TEMPLATE
std::optional<std::vector<example>> RECURSION_SYNTHESIZER::learn_steps(const function_signature& step_signature,
                                                                       const std::vector<example>& rows,
                                                                       const std::any& base,
                                                                       const std::vector<size_t>& kept) const {
    learning learned{.outputs = {}, .steps = {}, .conflicting = false};
    for (const example& row : rows)
        learned.outputs.emplace(print_value_.print_value(recursive_type_, row.inputs.front()), row.output);
    size_t seen = 0;
    do {
        seen = learned.steps.size();
        for (const example& row : rows)
            learn_value(step_signature, base, kept, row.inputs.front(), learned);
        if (learned.conflicting) return std::nullopt;
    } while (learned.steps.size() > seen);
    std::vector<example> step_rows;
    for (const auto& [key, step_row] : learned.steps)
        step_rows.push_back(step_row);
    return step_rows;
}

// A value's output: the base when it does not split, its row's output, or the output of a step row seen with its
// inputs; nothing when it is none of these. A value whose children's outputs are known and whose own output is known
// adds the step row it gives.
RECURSION_SYNTHESIZER_TEMPLATE
std::optional<std::any> RECURSION_SYNTHESIZER::learn_value(const function_signature& step_signature,
                                                           const std::any& base, const std::vector<size_t>& kept,
                                                           const std::any& folded, learning& learned) const {
    const std::optional<value_split> split = split_value_.split_value(folded);
    if (!split.has_value()) return base;
    std::vector<std::any> arguments = split.value().fields;
    bool children_known = true;
    for (const std::any& child : split.value().children) {
        const std::optional<std::any> child_output = learn_value(step_signature, base, kept, child, learned);
        children_known = children_known && child_output.has_value();
        arguments.push_back(child_output.has_value() ? child_output.value() : std::any());
    }
    const auto known = learned.outputs.find(print_value_.print_value(recursive_type_, folded));
    const std::optional<std::any> output =
        known == learned.outputs.end() ? std::nullopt : std::optional<std::any>(known->second);
    if (!children_known) return output;
    std::string key;
    std::vector<std::any> inputs;
    for (const size_t argument : kept) {
        key += print_value_.print_value(step_signature.parameter_types[argument], arguments[argument]) + "\x1f";
        inputs.push_back(arguments[argument]);
    }
    const auto step = learned.steps.find(key);
    if (step == learned.steps.end()) {
        if (output.has_value())
            learned.steps.emplace(key, example{.inputs = std::move(inputs), .output = output.value()});
        return output;
    }
    if (output.has_value() &&
        !compare_values_.compare_values(step_signature.return_type, step->second.output, output.value()))
        learned.conflicting = true;
    return step->second.output;
}

// Whether folding the step from the base over every row's value gives the row's output.
RECURSION_SYNTHESIZER_TEMPLATE
bool RECURSION_SYNTHESIZER::fold_rows(const definition_t& step, const std::any& base,
                                      const function_signature& signature, const std::vector<example>& rows) const {
    for (const example& row : rows) {
        const std::optional<std::any> folded = fold_value(*step, base, row.inputs.front());
        if (!folded.has_value()) return false;
        if (!compare_values_.compare_values(signature.return_type, folded.value(), row.output)) return false;
    }
    return true;
}

// The fold of the step from the base over a value; nothing when a step fails.
RECURSION_SYNTHESIZER_TEMPLATE
std::optional<std::any> RECURSION_SYNTHESIZER::fold_value(const function_definition& step, const std::any& base,
                                                          const std::any& folded) const {
    const std::optional<value_split> split = split_value_.split_value(folded);
    if (!split.has_value()) return base;
    std::vector<std::any> arguments = split.value().fields;
    for (const std::any& child : split.value().children) {
        const std::optional<std::any> child_output = fold_value(step, base, child);
        if (!child_output.has_value()) return std::nullopt;
        arguments.push_back(child_output.value());
    }
    record scratch{.output = {}, .steps = 0, .evaluations = {}};
    size_t remaining_steps = steps_per_step_;
    try {
        return step.callable(scratch, remaining_steps, arguments.data());
    } catch (const evaluation_failure&) {
        return std::nullopt;
    }
}

// The step that hands the kept arguments to the inner definition and ignores the rest.
RECURSION_SYNTHESIZER_TEMPLATE
std::shared_ptr<const function_definition> RECURSION_SYNTHESIZER::write_step(const function_signature& step_signature,
                                                                             const std::vector<size_t>& kept,
                                                                             const definition_t& inner) const {
    std::vector<term> arguments;
    for (const size_t argument : kept)
        arguments.push_back(term{.content = term::param{.index = argument}});
    return make_definition_.make_definition(
        "step", write_term_.write_term(step_signature.parameter_types,
                                       term{.content = term::call{.definition = inner,
                                                                  .children = std::move(arguments)}}));
}

// fold(step, base, x0), as a definition over the signature.
RECURSION_SYNTHESIZER_TEMPLATE
std::shared_ptr<const function_definition> RECURSION_SYNTHESIZER::write_fold(const function_signature& signature,
                                                                             const definition_t& step,
                                                                             const std::any& base) const {
    const term folded{.content = term::call{
                          .definition = folds_.at(signature.return_type),
                          .children = {term{.content = term::reference{
                                           .definition = unwrap_definition_.unwrap_definition(step)}},
                                       term{.content = term::call{.definition = make_literal_.make_literal(
                                                                      signature.return_type, base),
                                                                  .children = {}}},
                                       term{.content = term::param{.index = 0}}}}};
    return make_definition_.make_definition("folded", write_term_.write_term(signature.parameter_types, folded));
}

#undef RECURSION_SYNTHESIZER_TEMPLATE
#undef RECURSION_SYNTHESIZER

#endif
