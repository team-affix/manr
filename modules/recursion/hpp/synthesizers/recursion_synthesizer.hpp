#ifndef RECURSION_SYNTHESIZER_HPP
#define RECURSION_SYNTHESIZER_HPP

#include <algorithm>
#include <any>
#include <cstddef>
#include <map>
#include <memory>
#include <optional>
#include <set>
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
#include "value_objects/recursion_value_split.hpp"

// The steps one step of a fold may take, and the most arguments a step may have for narrower keys to be tried,
// unless the caller says otherwise.
inline constexpr size_t k_recursion_default_steps_per_step = 1000;
inline constexpr size_t k_recursion_default_max_keyed_arguments = 6;
// The most enumerated steps tried when no step is read off the data, unless the caller says otherwise.
inline constexpr size_t k_recursion_default_max_searched_steps = 20000;
// The most splitting rows whose arguments probe the searched steps, unless the caller says otherwise.
inline constexpr size_t k_recursion_default_max_probed_rows = 8;

// Proposes fold(step, base, x) for a function of a value x of a recursive type: the recursion cut. A table on such
// values is redrawn as one step per level, step(fields..., fold(child)...), over the value's split (a tree node's
// integer and subtrees, a list's head and tail, a count and the count one less), and the step is a cut of its own.
// The function's other arguments are its context: the step may take them first, handed to it by partial
// application, fold(partial(step, c...), base, x). The base is the one output the rows whose value does not split
// give, or else a context argument each of them passes through (appending is foldr(cons, ys, xs)). Each argument of
// the recursive type is tried as x in turn, and with context a key is fitted only when its step rows are at least
// as many as the contexts seen: the data must show the recursion.
//
// The step's rows are the inputs it is seen to take while the data is folded: a value whose children's outputs are
// known gives the step its context, its fields and those outputs, and its own output when it is a row (under the
// same context); a value that is no row takes its output from a step row already seen with the same inputs. Rows are
// read until none is added. The step is keyed first on all its arguments, then on the fewest that still give one
// output per key, the children's outputs before the fields and the fields before the context. On each key it is
// every candidate the collector proposes on its rows, then, on a key keeping no context, the table of its rows, a
// lookup the case laws then reduce like any table (a table keyed on the context would be one of the whole function);
// a step on fewer arguments is written with the candidate inlined on them, and takes only the context
// it keeps. It is kept only when folding every row's value gives its output, and a step that only calls another
// definition on its arguments in order is that definition.
//
// When no step is read off the data (a list's tails are seldom rows themselves), the steps are searched: each term the
// enumerator gives on the step's arguments, in order of size, probed on the first splitting rows' context and fields
// with the row's own output or base for each child, is kept when folding every row's value gives its output; it takes
// all the context. When no row's value fails to split, the base is not shown: each seed of the result type the caller
// gives (an identity, say) is tried as the base of a searched fold. Failing that, they are searched again with the
// whole value folded as one more context argument, its last, fold(partial(step, c..., x), base, x): a count's divisors
// are counted over the count with the count at hand.
template<typename ICollectCandidates, typename ISynthesizeLookup, typename IEnumerateTerms, typename ISplitValue,
         typename IPrintValue, typename ICompareValues, typename IUnwrapDefinition, typename IMakeLiteral,
         typename IMakePartial, typename IInlineCall, typename IWriteTerm, typename IMakeDefinition>
struct recursion_synthesizer {
    recursion_synthesizer(ICollectCandidates& collect_candidates, ISynthesizeLookup& synthesize_lookup,
                          IEnumerateTerms& enumerate_terms,
                          ISplitValue& split_value, IPrintValue& print_value, ICompareValues& compare_values,
                          IUnwrapDefinition& unwrap_definition, IMakeLiteral& make_literal,
                          IMakePartial& make_partial, IInlineCall& inline_call, IWriteTerm& write_term,
                          IMakeDefinition& make_definition,
                          const type* recursive_type, std::vector<const type*> field_types, size_t child_count,
                          std::map<const type*, std::shared_ptr<const function_definition>> folds,
                          std::map<const type*, std::vector<std::any>> seeds,
                          size_t steps_per_step = k_recursion_default_steps_per_step,
                          size_t max_keyed_arguments = k_recursion_default_max_keyed_arguments,
                          size_t max_searched_steps = k_recursion_default_max_searched_steps,
                          size_t max_probed_rows = k_recursion_default_max_probed_rows);
    std::shared_ptr<const function_definition> synthesize(const function_signature& signature,
                                                          const std::vector<example>& rows) const;
private:
    using definition_t = std::shared_ptr<const function_definition>;
    // One row seen from the recursion: its context's values and their print, the value folded and the row's base.
    struct folded_row {
        std::vector<std::any> context;
        std::string context_key;
        std::any folded;
        std::any base;
        std::any output;
    };
    // What is known while the data is folded: each row value's output, by the print of its context and its own, and
    // the step rows seen so far, by the print of the arguments they are keyed on.
    struct learning {
        std::map<std::string, std::any> outputs;
        std::map<std::string, example> steps;
        bool conflicting;
    };

    definition_t synthesize_at(const function_signature& signature, const std::vector<example>& rows,
                               size_t position) const;
    std::optional<std::vector<example>> read_base_rows(const function_signature& signature,
                                                       const std::vector<example>& rows, size_t position) const;
    std::vector<std::vector<size_t>> list_keys(size_t context_count) const;
    definition_t fit_fold(const function_signature& signature, const std::vector<example>& rows, size_t position,
                          const std::vector<size_t>& context_positions, const function_signature& step_signature,
                          const term& base, const std::any& first_base, std::optional<size_t> passed) const;
    definition_t search_steps(const function_signature& signature, const function_signature& step_signature,
                              size_t position, const std::vector<size_t>& context_positions,
                              const std::vector<folded_row>& folded_rows, const term& base) const;
    std::optional<std::vector<example>> learn_steps(const function_signature& step_signature,
                                                    const std::vector<folded_row>& folded_rows,
                                                    const std::vector<size_t>& kept) const;
    std::optional<std::any> learn_value(const function_signature& step_signature, const folded_row& row,
                                        const std::vector<size_t>& kept, const std::any& folded,
                                        learning& learned) const;
    bool fold_rows(const function_definition& step, const std::vector<size_t>& captured,
                   const function_signature& signature, const std::vector<folded_row>& folded_rows) const;
    std::optional<std::any> fold_value(const function_definition& step, const std::vector<std::any>& captured,
                                       const std::any& base, const std::any& folded) const;
    definition_t write_step(const function_signature& step_signature, const std::vector<size_t>& kept,
                            size_t context_count, const definition_t& inner) const;
    definition_t write_fold(const function_signature& signature, size_t position,
                            const std::vector<size_t>& context_positions, const std::vector<size_t>& captured,
                            const definition_t& step, const term& base) const;

    ICollectCandidates& collect_candidates_;
    ISynthesizeLookup& synthesize_lookup_;
    IEnumerateTerms& enumerate_terms_;
    ISplitValue& split_value_;
    IPrintValue& print_value_;
    ICompareValues& compare_values_;
    IUnwrapDefinition& unwrap_definition_;
    IMakeLiteral& make_literal_;
    IMakePartial& make_partial_;
    IInlineCall& inline_call_;
    IWriteTerm& write_term_;
    IMakeDefinition& make_definition_;
    const type* recursive_type_;
    std::vector<const type*> field_types_;
    size_t child_count_;
    std::map<const type*, definition_t> folds_;
    std::map<const type*, std::vector<std::any>> seeds_;
    size_t steps_per_step_;
    size_t max_keyed_arguments_;
    size_t max_searched_steps_;
    size_t max_probed_rows_;
};

#define RECURSION_SYNTHESIZER_TEMPLATE                                                                                 \
    template<typename ICollectCandidates, typename ISynthesizeLookup, typename IEnumerateTerms, typename ISplitValue,  \
             typename IPrintValue, typename ICompareValues, typename IUnwrapDefinition, typename IMakeLiteral,         \
             typename IMakePartial, typename IInlineCall, typename IWriteTerm, typename IMakeDefinition>
#define RECURSION_SYNTHESIZER                                                                                          \
    recursion_synthesizer<ICollectCandidates, ISynthesizeLookup, IEnumerateTerms, ISplitValue, IPrintValue,            \
                          ICompareValues, IUnwrapDefinition, IMakeLiteral, IMakePartial, IInlineCall, IWriteTerm,      \
                          IMakeDefinition>

RECURSION_SYNTHESIZER_TEMPLATE
RECURSION_SYNTHESIZER::recursion_synthesizer(ICollectCandidates& collect_candidates,
                                             ISynthesizeLookup& synthesize_lookup, IEnumerateTerms& enumerate_terms,
                                             ISplitValue& split_value,
                                             IPrintValue& print_value, ICompareValues& compare_values,
                                             IUnwrapDefinition& unwrap_definition, IMakeLiteral& make_literal,
                                             IMakePartial& make_partial, IInlineCall& inline_call,
                                             IWriteTerm& write_term,
                                             IMakeDefinition& make_definition, const type* recursive_type,
                                             std::vector<const type*> field_types, size_t child_count,
                                             std::map<const type*, definition_t> folds,
                                             std::map<const type*, std::vector<std::any>> seeds,
                                             size_t steps_per_step,
                                             size_t max_keyed_arguments, size_t max_searched_steps,
                                             size_t max_probed_rows)
    : collect_candidates_(collect_candidates)
    , synthesize_lookup_(synthesize_lookup)
    , enumerate_terms_(enumerate_terms)
    , split_value_(split_value)
    , print_value_(print_value)
    , compare_values_(compare_values)
    , unwrap_definition_(unwrap_definition)
    , make_literal_(make_literal)
    , make_partial_(make_partial)
    , inline_call_(inline_call)
    , write_term_(write_term)
    , make_definition_(make_definition)
    , recursive_type_(recursive_type)
    , field_types_(std::move(field_types))
    , child_count_(child_count)
    , folds_(std::move(folds))
    , seeds_(std::move(seeds))
    , steps_per_step_(steps_per_step)
    , max_keyed_arguments_(max_keyed_arguments)
    , max_searched_steps_(max_searched_steps)
    , max_probed_rows_(max_probed_rows) {}

RECURSION_SYNTHESIZER_TEMPLATE
std::shared_ptr<const function_definition> RECURSION_SYNTHESIZER::synthesize(const function_signature& signature,
                                                                             const std::vector<example>& rows) const {
    if (!folds_.contains(signature.return_type)) return nullptr;
    for (size_t position = 0; position < signature.parameter_types.size(); ++position) {
        if (signature.parameter_types[position] != recursive_type_) continue;
        const definition_t found = synthesize_at(signature, rows, position);
        if (found != nullptr) return found;
    }
    return nullptr;
}

// The fold over the argument at the position, with the others as its context, from a base that is one output, or
// else a context argument every base row passes through; with context, a key is fitted only when the data shows the
// step at least once per context.
RECURSION_SYNTHESIZER_TEMPLATE
std::shared_ptr<const function_definition> RECURSION_SYNTHESIZER::synthesize_at(const function_signature& signature,
                                                                                const std::vector<example>& rows,
                                                                                size_t position) const {
    const std::optional<std::vector<example>> base_rows = read_base_rows(signature, rows, position);
    if (!base_rows.has_value()) return nullptr;
    std::vector<size_t> context_positions;
    function_signature step_signature{.parameter_types = {}, .return_type = signature.return_type};
    for (size_t argument = 0; argument < signature.parameter_types.size(); ++argument) {
        if (argument == position) continue;
        context_positions.push_back(argument);
        step_signature.parameter_types.push_back(signature.parameter_types[argument]);
    }
    const size_t context_count = context_positions.size();
    step_signature.parameter_types.insert(step_signature.parameter_types.end(), field_types_.begin(),
                                          field_types_.end());
    for (size_t child = 0; child < child_count_; ++child)
        step_signature.parameter_types.push_back(signature.return_type);
    if (base_rows.value().empty()) {
        const auto seeded = seeds_.find(signature.return_type);
        if (seeded == seeds_.end() || max_searched_steps_ == 0) return nullptr;
        for (const std::any& seed : seeded->second) {
            const term base{.content = term::call{.definition = make_literal_.make_literal(signature.return_type, seed),
                                                  .children = {}}};
            const definition_t fitted =
                fit_fold(signature, rows, position, context_positions, step_signature, base, seed, std::nullopt);
            if (fitted != nullptr) return fitted;
        }
        return nullptr;
    }
    const std::any& first_base = base_rows.value().front().output;
    bool one_base = true;
    for (const example& base_row : base_rows.value())
        one_base = one_base && compare_values_.compare_values(signature.return_type, base_row.output, first_base);
    std::optional<size_t> passed;
    for (size_t context = 0; context < context_count && !one_base && !passed.has_value(); ++context) {
        if (step_signature.parameter_types[context] != signature.return_type) continue;
        bool passes = true;
        for (const example& base_row : base_rows.value())
            passes = passes && compare_values_.compare_values(signature.return_type, base_row.inputs[context],
                                                              base_row.output);
        if (passes) passed = context;
    }
    if (!one_base && !passed.has_value()) return nullptr;
    const term base = one_base ? term{.content = term::call{
                                          .definition = make_literal_.make_literal(signature.return_type, first_base),
                                          .children = {}}}
                               : term{.content = term::param{.index = context_positions[passed.value()]}};
    return fit_fold(signature, rows, position, context_positions, step_signature, base, first_base,
                    one_base ? std::nullopt : passed);
}

// The fold from the base, the given value on every row or, when passed, that context argument: first each key's
// candidates on the step rows the data shows, then the searched steps.
RECURSION_SYNTHESIZER_TEMPLATE
std::shared_ptr<const function_definition> RECURSION_SYNTHESIZER::fit_fold(
    const function_signature& signature, const std::vector<example>& rows, size_t position,
    const std::vector<size_t>& context_positions, const function_signature& step_signature, const term& base,
    const std::any& first_base, std::optional<size_t> passed) const {
    const size_t context_count = context_positions.size();
    std::vector<folded_row> folded_rows;
    std::set<std::string> contexts;
    for (const example& row : rows) {
        folded_row made{.context = {}, .context_key = "", .folded = row.inputs[position], .base = first_base,
                        .output = row.output};
        for (const size_t argument : context_positions) {
            made.context.push_back(row.inputs[argument]);
            made.context_key += print_value_.print_value(signature.parameter_types[argument],
                                                         row.inputs[argument]) + "\x1e";
        }
        if (passed.has_value()) made.base = made.context[passed.value()];
        contexts.insert(made.context_key);
        folded_rows.push_back(std::move(made));
    }
    for (const std::vector<size_t>& kept : list_keys(context_count)) {
        const std::optional<std::vector<example>> step_rows = learn_steps(step_signature, folded_rows, kept);
        if (!step_rows.has_value() || step_rows.value().empty()) continue;
        if (context_count > 0 && step_rows.value().size() < contexts.size()) continue;
        function_signature kept_signature{.parameter_types = {}, .return_type = signature.return_type};
        for (const size_t argument : kept)
            kept_signature.parameter_types.push_back(step_signature.parameter_types[argument]);
        std::vector<definition_t> inners = collect_candidates_.collect_candidates(kept_signature, step_rows.value());
        const bool keeps_all = kept.size() == step_signature.parameter_types.size();
        std::vector<size_t> captured;
        for (const size_t argument : kept)
            if (argument < context_count) captured.push_back(argument);
        const definition_t table =
            captured.empty() ? synthesize_lookup_.synthesize(kept_signature, step_rows.value()) : nullptr;
        if (table != nullptr) inners.push_back(table);
        for (const definition_t& inner : inners) {
            const definition_t step = keeps_all ? inner : write_step(step_signature, kept, context_count, inner);
            if (!fold_rows(*step, captured, signature, folded_rows)) continue;
            return write_fold(signature, position, context_positions, captured, step, base);
        }
    }
    const definition_t searched =
        search_steps(signature, step_signature, position, context_positions, folded_rows, base);
    if (searched != nullptr) return searched;
    std::vector<size_t> whole_positions = context_positions;
    whole_positions.push_back(position);
    function_signature whole_signature = step_signature;
    whole_signature.parameter_types.insert(whole_signature.parameter_types.begin() + context_count, recursive_type_);
    std::vector<folded_row> whole_rows = folded_rows;
    for (folded_row& row : whole_rows)
        row.context.push_back(row.folded);
    return search_steps(signature, whole_signature, position, whole_positions, whole_rows, base);
}

// The rows whose value at the position does not split, on their context; nothing when two with one context give two
// outputs, or with no context two give two outputs.
RECURSION_SYNTHESIZER_TEMPLATE
std::optional<std::vector<example>> RECURSION_SYNTHESIZER::read_base_rows(const function_signature& signature,
                                                                          const std::vector<example>& rows,
                                                                          size_t position) const {
    std::map<std::string, example> based;
    for (const example& row : rows) {
        if (split_value_.split_value(row.inputs[position]).has_value()) continue;
        example base_row{.inputs = {}, .output = row.output};
        std::string key;
        for (size_t argument = 0; argument < row.inputs.size(); ++argument) {
            if (argument == position) continue;
            base_row.inputs.push_back(row.inputs[argument]);
            key += print_value_.print_value(signature.parameter_types[argument], row.inputs[argument]) + "\x1e";
        }
        const auto [found, inserted] = based.emplace(key, base_row);
        if (!inserted && !compare_values_.compare_values(signature.return_type, found->second.output, row.output))
            return std::nullopt;
    }
    std::vector<example> base_rows;
    for (const auto& [key, base_row] : based)
        base_rows.push_back(base_row);
    return base_rows;
}

// Every key, as the step arguments it keeps: all of them first, then, unless the step has more than the most keyed
// arguments, the fewest, and of as many those with the fewest fields and context, the children's outputs before the
// fields and the fields before the context.
RECURSION_SYNTHESIZER_TEMPLATE
std::vector<std::vector<size_t>> RECURSION_SYNTHESIZER::list_keys(size_t context_count) const {
    const size_t named_count = context_count + field_types_.size();
    const size_t argument_count = named_count + child_count_;
    std::vector<size_t> order;
    for (size_t child = 0; child < child_count_; ++child)
        order.push_back(named_count + child);
    for (size_t field = 0; field < field_types_.size(); ++field)
        order.push_back(context_count + field);
    for (size_t context = 0; context < context_count; ++context)
        order.push_back(context);
    std::vector<size_t> all;
    for (size_t argument = 0; argument < argument_count; ++argument)
        all.push_back(argument);
    std::vector<std::vector<size_t>> keys{all};
    if (argument_count > max_keyed_arguments_) return keys;
    for (size_t kept_count = 1; kept_count < argument_count; ++kept_count)
        for (size_t named = 0; named <= kept_count; ++named)
            for (size_t chosen = 1; chosen < (size_t(1) << argument_count); ++chosen) {
                std::vector<size_t> kept;
                size_t named_kept = 0;
                for (size_t position = 0; position < argument_count; ++position) {
                    if ((chosen >> position & 1) == 0) continue;
                    kept.push_back(order[position]);
                    named_kept += order[position] < named_count ? 1 : 0;
                }
                if (kept.size() != kept_count || named_kept != named) continue;
                std::sort(kept.begin(), kept.end());
                keys.push_back(kept);
            }
    return keys;
}

// The first enumerated step, in order of size, that folds every row's value to its output, taking all the context;
// the terms are probed on each splitting row's context and fields, with each child's output its row's output or base.
RECURSION_SYNTHESIZER_TEMPLATE
std::shared_ptr<const function_definition> RECURSION_SYNTHESIZER::search_steps(
    const function_signature& signature, const function_signature& step_signature, size_t position,
    const std::vector<size_t>& context_positions, const std::vector<folded_row>& folded_rows,
    const term& base) const {
    if (max_searched_steps_ == 0) return nullptr;
    std::vector<std::vector<std::any>> probes;
    size_t probed = 0;
    for (const folded_row& row : folded_rows) {
        if (probed == max_probed_rows_) break;
        const std::optional<recursion_value_split> split = split_value_.split_value(row.folded);
        if (!split.has_value()) continue;
        ++probed;
        for (size_t chosen = 0; chosen < (size_t(1) << child_count_); ++chosen) {
            std::vector<std::any> probe = row.context;
            probe.insert(probe.end(), split.value().fields.begin(), split.value().fields.end());
            for (size_t child = 0; child < child_count_; ++child)
                probe.push_back((chosen >> child & 1) == 0 ? row.output : row.base);
            probes.push_back(std::move(probe));
        }
    }
    if (probes.empty()) return nullptr;
    std::vector<size_t> captured;
    for (size_t context = 0; context < context_positions.size(); ++context)
        captured.push_back(context);
    size_t tried = 0;
    for (const auto& banked : enumerate_terms_.enumerate_terms(step_signature.parameter_types, probes)) {
        if (tried == max_searched_steps_) break;
        if (banked.value_type != signature.return_type) continue;
        ++tried;
        const definition_t step = make_definition_.make_definition(
            "step", write_term_.write_term(step_signature.parameter_types, banked.built));
        if (!fold_rows(*step, captured, signature, folded_rows)) continue;
        return write_fold(signature, position, context_positions, captured, step, base);
    }
    return nullptr;
}

// The step rows seen while every row's value is folded, keyed on the kept arguments and read until none is added;
// nothing when two give one key two outputs.
RECURSION_SYNTHESIZER_TEMPLATE
std::optional<std::vector<example>> RECURSION_SYNTHESIZER::learn_steps(const function_signature& step_signature,
                                                                       const std::vector<folded_row>& folded_rows,
                                                                       const std::vector<size_t>& kept) const {
    learning learned{.outputs = {}, .steps = {}, .conflicting = false};
    for (const folded_row& row : folded_rows)
        learned.outputs.emplace(row.context_key + print_value_.print_value(recursive_type_, row.folded), row.output);
    size_t seen = 0;
    do {
        seen = learned.steps.size();
        for (const folded_row& row : folded_rows)
            learn_value(step_signature, row, kept, row.folded, learned);
        if (learned.conflicting) return std::nullopt;
    } while (learned.steps.size() > seen);
    std::vector<example> step_rows;
    for (const auto& [key, step_row] : learned.steps)
        step_rows.push_back(step_row);
    return step_rows;
}

// A value's output under a row's context: the row's base when it does not split, the output of a row with that
// context and value, or the output of a step row seen with its inputs; nothing when it is none of these. A value
// whose children's outputs are known and whose own output is known adds the step row it gives.
RECURSION_SYNTHESIZER_TEMPLATE
std::optional<std::any> RECURSION_SYNTHESIZER::learn_value(const function_signature& step_signature,
                                                           const folded_row& row, const std::vector<size_t>& kept,
                                                           const std::any& folded, learning& learned) const {
    const std::optional<recursion_value_split> split = split_value_.split_value(folded);
    if (!split.has_value()) return row.base;
    std::vector<std::any> arguments = row.context;
    arguments.insert(arguments.end(), split.value().fields.begin(), split.value().fields.end());
    bool children_known = true;
    for (const std::any& child : split.value().children) {
        const std::optional<std::any> child_output = learn_value(step_signature, row, kept, child, learned);
        children_known = children_known && child_output.has_value();
        arguments.push_back(child_output.has_value() ? child_output.value() : std::any());
    }
    const auto known = learned.outputs.find(row.context_key + print_value_.print_value(recursive_type_, folded));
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

// Whether folding the step, handed the captured context, from each row's base over its value gives the row's output.
RECURSION_SYNTHESIZER_TEMPLATE
bool RECURSION_SYNTHESIZER::fold_rows(const function_definition& step, const std::vector<size_t>& captured,
                                      const function_signature& signature,
                                      const std::vector<folded_row>& folded_rows) const {
    for (const folded_row& row : folded_rows) {
        std::vector<std::any> captured_values;
        for (const size_t context : captured)
            captured_values.push_back(row.context[context]);
        const std::optional<std::any> folded = fold_value(step, captured_values, row.base, row.folded);
        if (!folded.has_value()) return false;
        if (!compare_values_.compare_values(signature.return_type, folded.value(), row.output)) return false;
    }
    return true;
}

// The fold of the step from the base over a value; nothing when a step fails.
RECURSION_SYNTHESIZER_TEMPLATE
std::optional<std::any> RECURSION_SYNTHESIZER::fold_value(const function_definition& step,
                                                          const std::vector<std::any>& captured,
                                                          const std::any& base, const std::any& folded) const {
    const std::optional<recursion_value_split> split = split_value_.split_value(folded);
    if (!split.has_value()) return base;
    std::vector<std::any> arguments = captured;
    arguments.insert(arguments.end(), split.value().fields.begin(), split.value().fields.end());
    for (const std::any& child : split.value().children) {
        const std::optional<std::any> child_output = fold_value(step, captured, base, child);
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

// The step on the kept context, the fields and the children's outputs, with the inner definition inlined on the kept
// arguments.
RECURSION_SYNTHESIZER_TEMPLATE
std::shared_ptr<const function_definition> RECURSION_SYNTHESIZER::write_step(const function_signature& step_signature,
                                                                             const std::vector<size_t>& kept,
                                                                             size_t context_count,
                                                                             const definition_t& inner) const {
    std::vector<const type*> parameter_types;
    std::vector<size_t> renumbered(step_signature.parameter_types.size(), 0);
    for (size_t argument = 0; argument < step_signature.parameter_types.size(); ++argument) {
        const bool kept_context =
            argument < context_count && std::find(kept.begin(), kept.end(), argument) != kept.end();
        if (argument < context_count && !kept_context) continue;
        renumbered[argument] = parameter_types.size();
        parameter_types.push_back(step_signature.parameter_types[argument]);
    }
    std::vector<term> arguments;
    for (const size_t argument : kept)
        arguments.push_back(term{.content = term::param{.index = renumbered[argument]}});
    return make_definition_.make_definition(
        "step", write_term_.write_term(std::move(parameter_types),
                                       inline_call_.inline_call(inner, std::move(arguments))));
}

// fold(step, base, x), or fold(partial(step, c...), base, x) when the step takes context, as a definition over the
// signature.
RECURSION_SYNTHESIZER_TEMPLATE
std::shared_ptr<const function_definition> RECURSION_SYNTHESIZER::write_fold(
    const function_signature& signature, size_t position, const std::vector<size_t>& context_positions,
    const std::vector<size_t>& captured, const definition_t& step, const term& base) const {
    const definition_t unwrapped = unwrap_definition_.unwrap_definition(step);
    term stepped{.content = term::reference{.definition = unwrapped}};
    if (!captured.empty()) {
        std::vector<term> partial_arguments{stepped};
        for (const size_t context : captured)
            partial_arguments.push_back(term{.content = term::param{.index = context_positions[context]}});
        stepped = term{.content = term::call{
                           .definition = make_partial_.make_partial(unwrapped->function_type, captured.size()),
                           .children = std::move(partial_arguments)}};
    }
    const term folded{.content = term::call{.definition = folds_.at(signature.return_type),
                                            .children = {stepped, base,
                                                         term{.content = term::param{.index = position}}}}};
    return make_definition_.make_definition("folded", write_term_.write_term(signature.parameter_types, folded));
}

#undef RECURSION_SYNTHESIZER_TEMPLATE
#undef RECURSION_SYNTHESIZER

#endif
