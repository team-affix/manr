#ifndef RECURSION_SYNTHESIZER_HPP
#define RECURSION_SYNTHESIZER_HPP

#include <algorithm>
#include <any>
#include <cstddef>
#include <limits>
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
// The deepest values whose rows the step is solved on when no step is read off the data, and the steps a model of
// the step's rows may take on them, unless the caller says otherwise.
inline constexpr size_t k_recursion_default_max_inferred_depth = 12;
inline constexpr size_t k_recursion_default_step_budget = 100000;
// The most assignments of a row's unknown elements that are tried, and the most of them a row chooses between by
// solving each, unless the caller says otherwise.
inline constexpr size_t k_recursion_default_max_assignments = 4096;
inline constexpr size_t k_recursion_default_max_choices = 6;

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
// When no step is read off the data (a list's tails are seldom rows themselves), the step is solved on rows it is
// given, from the shallowest values up, and its body is the solver's: a model of its rows, reduced by cut
// replacement. A value one split deep folds its children to the base, so its row shows the step's inputs and output
// at once; at each depth, every row's value no deeper gives the step its context, its fields and each child folded
// by the step solved at the depth before, with the row's output; a depth whose rows the step already gives is not
// solved again. A fold also hides the in-between values, but a combiner of the result type reads them: the step is
// taken to be combiner(element(c..., f..., base...), combiner(r0, combiner(r1, ...))). Of a result type with few
// values (or else the values the rows' outputs and bases take), each row's unknown elements are tried on every
// value, and an element is forced when every assignment the combiner folds to the row's output gives it one value;
// when the element solved on the forced rows does not fold every row, a row with few such assignments chooses the one
// whose element is smallest. The step the element makes is solved again on every row. The smallest step that
// folds every row's value to its output is kept; it takes all the context. Failing that, the step is solved again,
// with no combiner, with the whole value folded as one more context argument, its last,
// fold(partial(step, c..., x), base, x): a count's divisors are counted over the count with the count at hand. A
// step is solved only when every argument it takes is of a type given: solving a step on rows of lists is costly.
template<typename ICollectCandidates, typename ISynthesizeLookup, typename ISolveModel, typename ICountSize,
         typename ISplitValue, typename IPrintValue, typename ICompareValues, typename IUnwrapDefinition,
         typename IMakeLiteral, typename IMakePartial, typename IInlineCall, typename IWriteTerm,
         typename IMakeDefinition>
struct recursion_synthesizer {
    recursion_synthesizer(ICollectCandidates& collect_candidates, ISynthesizeLookup& synthesize_lookup,
                          ISolveModel& solve_model, ICountSize& count_size,
                          ISplitValue& split_value, IPrintValue& print_value, ICompareValues& compare_values,
                          IUnwrapDefinition& unwrap_definition, IMakeLiteral& make_literal,
                          IMakePartial& make_partial, IInlineCall& inline_call, IWriteTerm& write_term,
                          IMakeDefinition& make_definition,
                          const type* recursive_type, std::vector<const type*> field_types, size_t child_count,
                          std::map<const type*, std::shared_ptr<const function_definition>> folds,
                          std::map<const type*, std::vector<std::shared_ptr<const function_definition>>> combiners,
                          std::map<const type*, std::vector<std::any>> values,
                          std::set<const type*> inferred_types,
                          size_t steps_per_step = k_recursion_default_steps_per_step,
                          size_t max_keyed_arguments = k_recursion_default_max_keyed_arguments,
                          size_t max_inferred_depth = k_recursion_default_max_inferred_depth,
                          size_t step_budget = k_recursion_default_step_budget,
                          size_t max_assignments = k_recursion_default_max_assignments,
                          size_t max_choices = k_recursion_default_max_choices);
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
    definition_t infer_step(const function_signature& signature, const function_signature& step_signature,
                            size_t position, const std::vector<size_t>& context_positions,
                            const std::vector<folded_row>& folded_rows, const term& base,
                            const std::vector<definition_t>& combiners) const;
    definition_t induce_step(const function_signature& signature, const function_signature& step_signature,
                             const std::vector<size_t>& captured, const std::vector<folded_row>& folded_rows,
                             const definition_t& start, bool every_depth, size_t smaller_than) const;
    definition_t combine_step(const function_signature& step_signature, const definition_t& element,
                              const definition_t& combiner, const term& base) const;
    definition_t solve_element(const function_signature& signature, const function_signature& step_signature,
                               const std::vector<folded_row>& folded_rows, const definition_t& combiner,
                               size_t smaller_than) const;
    void keep_smaller(const definition_t& step, definition_t& smallest, size_t& smallest_size) const;
    definition_t solve_forced(const function_signature& step_signature,
                              const std::map<std::string, example>& forced) const;
    bool fold_forced(const function_signature& signature, const function_signature& step_signature,
                     const std::vector<folded_row>& folded_rows, const function_definition& combiner,
                     const function_definition& element) const;
    std::optional<std::vector<std::map<std::string, example>>> list_assignments(
        const function_signature& signature, const function_signature& step_signature, const folded_row& row,
        const function_definition& combiner, const std::vector<std::any>& values,
        const std::map<std::string, example>& forced) const;
    void collect_elements(const folded_row& row, const std::any& folded, const std::vector<const type*>& types,
                          std::map<std::string, std::vector<std::any>>& elements) const;
    std::optional<std::any> fold_elements(const folded_row& row, const std::any& folded,
                                          const std::vector<const type*>& types, const function_definition& combiner,
                                          const std::map<std::string, std::any>& assigned) const;
    std::vector<std::any> read_element_inputs(const folded_row& row, const std::any& folded) const;
    std::string print_inputs(const std::vector<const type*>& types, const std::vector<std::any>& inputs) const;
    size_t measure_depth(const std::any& folded) const;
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
    std::optional<std::any> call_step(const function_definition& step, std::vector<std::any>& arguments) const;
    definition_t write_step(const function_signature& step_signature, const std::vector<size_t>& kept,
                            size_t context_count, const definition_t& inner) const;
    definition_t write_fold(const function_signature& signature, size_t position,
                            const std::vector<size_t>& context_positions, const std::vector<size_t>& captured,
                            const definition_t& step, const term& base) const;

    ICollectCandidates& collect_candidates_;
    ISynthesizeLookup& synthesize_lookup_;
    ISolveModel& solve_model_;
    ICountSize& count_size_;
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
    std::map<const type*, std::vector<definition_t>> combiners_;
    std::map<const type*, std::vector<std::any>> values_;
    std::set<const type*> inferred_types_;
    size_t steps_per_step_;
    size_t max_keyed_arguments_;
    size_t max_inferred_depth_;
    size_t step_budget_;
    size_t max_assignments_;
    size_t max_choices_;
};

#define RECURSION_SYNTHESIZER_TEMPLATE                                                                                 \
    template<typename ICollectCandidates, typename ISynthesizeLookup, typename ISolveModel, typename ICountSize,       \
             typename ISplitValue, typename IPrintValue, typename ICompareValues, typename IUnwrapDefinition,          \
             typename IMakeLiteral, typename IMakePartial, typename IInlineCall, typename IWriteTerm,                  \
             typename IMakeDefinition>
#define RECURSION_SYNTHESIZER                                                                                          \
    recursion_synthesizer<ICollectCandidates, ISynthesizeLookup, ISolveModel, ICountSize, ISplitValue, IPrintValue,    \
                          ICompareValues, IUnwrapDefinition, IMakeLiteral, IMakePartial, IInlineCall, IWriteTerm,      \
                          IMakeDefinition>

RECURSION_SYNTHESIZER_TEMPLATE
RECURSION_SYNTHESIZER::recursion_synthesizer(ICollectCandidates& collect_candidates,
                                             ISynthesizeLookup& synthesize_lookup, ISolveModel& solve_model,
                                             ICountSize& count_size,
                                             ISplitValue& split_value,
                                             IPrintValue& print_value, ICompareValues& compare_values,
                                             IUnwrapDefinition& unwrap_definition, IMakeLiteral& make_literal,
                                             IMakePartial& make_partial, IInlineCall& inline_call,
                                             IWriteTerm& write_term,
                                             IMakeDefinition& make_definition, const type* recursive_type,
                                             std::vector<const type*> field_types, size_t child_count,
                                             std::map<const type*, definition_t> folds,
                                             std::map<const type*, std::vector<definition_t>> combiners,
                                             std::map<const type*, std::vector<std::any>> values,
                                             std::set<const type*> inferred_types,
                                             size_t steps_per_step, size_t max_keyed_arguments,
                                             size_t max_inferred_depth, size_t step_budget,
                                             size_t max_assignments, size_t max_choices)
    : collect_candidates_(collect_candidates)
    , synthesize_lookup_(synthesize_lookup)
    , solve_model_(solve_model)
    , count_size_(count_size)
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
    , combiners_(std::move(combiners))
    , values_(std::move(values))
    , inferred_types_(std::move(inferred_types))
    , steps_per_step_(steps_per_step)
    , max_keyed_arguments_(max_keyed_arguments)
    , max_inferred_depth_(max_inferred_depth)
    , step_budget_(step_budget)
    , max_assignments_(max_assignments)
    , max_choices_(max_choices) {}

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
    if (!base_rows.has_value() || base_rows.value().empty()) return nullptr;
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
// candidates on the step rows the data shows, then the step solved from the shallowest values up.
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
    const auto combined = combiners_.find(signature.return_type);
    const definition_t inferred =
        infer_step(signature, step_signature, position, context_positions, folded_rows, base,
                   combined == combiners_.end() ? std::vector<definition_t>{} : combined->second);
    if (inferred != nullptr) return inferred;
    std::vector<size_t> whole_positions = context_positions;
    whole_positions.push_back(position);
    function_signature whole_signature = step_signature;
    whole_signature.parameter_types.insert(whole_signature.parameter_types.begin() + context_count, recursive_type_);
    std::vector<folded_row> whole_rows = folded_rows;
    for (folded_row& row : whole_rows)
        row.context.push_back(row.folded);
    return infer_step(signature, whole_signature, position, whole_positions, whole_rows, base,
                      std::vector<definition_t>{});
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

// The smallest step induced from the rows the data shows: for each combiner given, the step combining
// an element solved on the values each row forces with the children's outputs, smaller than the smallest so far, as
// it is and induced again; then the step solved on the rows of values one split deep, induced depth by depth while
// smaller. The fold of the smallest that folds every row, taking all the context, or nothing, also when the step
// takes an argument of a type not given.
RECURSION_SYNTHESIZER_TEMPLATE
std::shared_ptr<const function_definition> RECURSION_SYNTHESIZER::infer_step(
    const function_signature& signature, const function_signature& step_signature, size_t position,
    const std::vector<size_t>& context_positions, const std::vector<folded_row>& folded_rows, const term& base,
    const std::vector<definition_t>& combiners) const {
    if (max_inferred_depth_ == 0) return nullptr;
    for (const type* const parameter_type : step_signature.parameter_types)
        if (!inferred_types_.contains(parameter_type)) return nullptr;
    std::vector<size_t> captured;
    for (size_t context = 0; context < context_positions.size(); ++context)
        captured.push_back(context);
    std::vector<example> shallow_rows;
    for (const folded_row& row : folded_rows) {
        if (measure_depth(row.folded) != 1) continue;
        shallow_rows.push_back(example{.inputs = read_element_inputs(row, row.folded), .output = row.output});
    }
    if (shallow_rows.empty()) return nullptr;
    definition_t smallest;
    size_t smallest_size = std::numeric_limits<size_t>::max();
    for (const definition_t& combiner : combiners) {
        const definition_t element = solve_element(signature, step_signature, folded_rows, combiner, smallest_size);
        if (element == nullptr) continue;
        const definition_t combined_step = combine_step(step_signature, element, combiner, base);
        if (fold_rows(*combined_step, captured, signature, folded_rows))
            keep_smaller(combined_step, smallest, smallest_size);
        keep_smaller(
            induce_step(signature, step_signature, captured, folded_rows, combined_step, false, smallest_size),
            smallest, smallest_size);
    }
    const definition_t solved = solve_model_.solve(step_signature, shallow_rows, step_budget_);
    if (solved != nullptr)
        keep_smaller(induce_step(signature, step_signature, captured, folded_rows, solved, true, smallest_size),
                     smallest, smallest_size);
    if (smallest == nullptr) return nullptr;
    return write_fold(signature, position, context_positions, captured, smallest, base);
}

// The element combined by the combiner with the children's outputs, solved on the element values the rows force:
// each row's unknown elements take every assignment of the result type's values (of a type with many, the values
// the rows' outputs and bases take), and an element is forced when every assignment the combiner folds to the row's
// output gives it one value; rows are read until none forces another. When the element solved on them does not fold
// every row, the row with the fewest such assignments, if few enough, chooses one: the assignment whose element is
// smallest is forced, and the rows are read again, a few times at most. Nothing when a row has no such assignment,
// none is forced, or the element is no smaller than the size given.
RECURSION_SYNTHESIZER_TEMPLATE
std::shared_ptr<const function_definition> RECURSION_SYNTHESIZER::solve_element(
    const function_signature& signature, const function_signature& step_signature,
    const std::vector<folded_row>& folded_rows, const definition_t& combiner, size_t smaller_than) const {
    const auto finite = values_.find(signature.return_type);
    std::vector<std::any> values;
    std::set<std::string> printed;
    for (const folded_row& row : folded_rows) {
        if (finite != values_.end()) break;
        if (printed.insert(print_value_.print_value(signature.return_type, row.output)).second)
            values.push_back(row.output);
        if (printed.insert(print_value_.print_value(signature.return_type, row.base)).second)
            values.push_back(row.base);
    }
    if (finite != values_.end()) values = finite->second;
    std::map<std::string, example> forced;
    definition_t element;
    for (size_t round = 0; round <= max_choices_; ++round) {
        std::optional<std::vector<std::map<std::string, example>>> fewest;
        for (size_t seen = forced.size() + 1; seen != forced.size();) {
            seen = forced.size();
            fewest.reset();
            for (const folded_row& row : folded_rows) {
                const std::optional<std::vector<std::map<std::string, example>>> assignments =
                    list_assignments(signature, step_signature, row, *combiner, values, forced);
                if (!assignments.has_value()) continue;
                if (assignments.value().empty()) return nullptr;
                std::map<std::string, example> agreed = assignments.value().front();
                for (const std::map<std::string, example>& assignment : assignments.value())
                    for (const auto& [key, element_row] : assignment)
                        if (agreed.contains(key) && !compare_values_.compare_values(
                                signature.return_type, agreed.at(key).output, element_row.output))
                            agreed.erase(key);
                forced.insert(agreed.begin(), agreed.end());
                if (assignments.value().size() < 2) continue;
                if (fewest.has_value() && fewest.value().size() <= assignments.value().size()) continue;
                fewest = assignments.value();
            }
        }
        if (forced.empty()) return nullptr;
        element = solve_forced(step_signature, forced);
        if (element == nullptr || count_size_.count_size(*element->expression) >= smaller_than) return nullptr;
        if (fold_forced(signature, step_signature, folded_rows, *combiner, *element)) return element;
        if (!fewest.has_value() || fewest.value().size() > max_choices_) break;
        definition_t smallest;
        size_t smallest_size = 0;
        size_t chosen = 0;
        for (size_t assignment = 0; assignment < fewest.value().size(); ++assignment) {
            std::map<std::string, example> choice = forced;
            choice.insert(fewest.value()[assignment].begin(), fewest.value()[assignment].end());
            const definition_t solved = solve_forced(step_signature, choice);
            if (solved == nullptr) continue;
            const size_t size = count_size_.count_size(*solved->expression);
            if (smallest != nullptr && size >= smallest_size) continue;
            smallest = solved;
            smallest_size = size;
            chosen = assignment;
        }
        if (smallest == nullptr) break;
        forced.insert(fewest.value()[chosen].begin(), fewest.value()[chosen].end());
    }
    return element;
}

// The step as the smallest, when it is smaller.
RECURSION_SYNTHESIZER_TEMPLATE
void RECURSION_SYNTHESIZER::keep_smaller(const definition_t& step, definition_t& smallest,
                                         size_t& smallest_size) const {
    if (step == nullptr) return;
    const size_t size = count_size_.count_size(*step->expression);
    if (size >= smallest_size) return;
    smallest = step;
    smallest_size = size;
}

// The element solved on the forced rows.
RECURSION_SYNTHESIZER_TEMPLATE
std::shared_ptr<const function_definition> RECURSION_SYNTHESIZER::solve_forced(
    const function_signature& step_signature, const std::map<std::string, example>& forced) const {
    std::vector<example> element_rows;
    for (const auto& [key, element_row] : forced)
        element_rows.push_back(element_row);
    return solve_model_.solve(step_signature, element_rows, step_budget_);
}

// Whether every row's value folds to its output with each step's element the element's output on its inputs.
RECURSION_SYNTHESIZER_TEMPLATE
bool RECURSION_SYNTHESIZER::fold_forced(const function_signature& signature,
                                        const function_signature& step_signature,
                                        const std::vector<folded_row>& folded_rows,
                                        const function_definition& combiner,
                                        const function_definition& element) const {
    const std::vector<const type*>& types = step_signature.parameter_types;
    for (const folded_row& row : folded_rows) {
        std::map<std::string, std::vector<std::any>> elements;
        collect_elements(row, row.folded, types, elements);
        std::map<std::string, std::any> assigned;
        for (const auto& [key, inputs] : elements) {
            std::vector<std::any> arguments = inputs;
            const std::optional<std::any> output = call_step(element, arguments);
            if (!output.has_value()) return false;
            assigned.emplace(key, output.value());
        }
        const std::optional<std::any> folded = fold_elements(row, row.folded, types, combiner, assigned);
        if (!folded.has_value() ||
            !compare_values_.compare_values(signature.return_type, folded.value(), row.output))
            return false;
    }
    return true;
}

// Every assignment of the row's unknown elements that the combiner folds to the row's output, each a forced row per
// element; nothing when the assignments are too many to try.
RECURSION_SYNTHESIZER_TEMPLATE
std::optional<std::vector<std::map<std::string, example>>> RECURSION_SYNTHESIZER::list_assignments(
    const function_signature& signature, const function_signature& step_signature, const folded_row& row,
    const function_definition& combiner, const std::vector<std::any>& values,
    const std::map<std::string, example>& forced) const {
    const std::vector<const type*>& types = step_signature.parameter_types;
    std::map<std::string, std::vector<std::any>> elements;
    collect_elements(row, row.folded, types, elements);
    std::vector<std::string> unknown;
    for (const auto& [key, inputs] : elements)
        if (!forced.contains(key)) unknown.push_back(key);
    size_t assignment_count = 1;
    for (size_t element = 0; element < unknown.size() && assignment_count <= max_assignments_; ++element)
        assignment_count *= values.size();
    if (assignment_count > max_assignments_) return std::nullopt;
    std::map<std::string, std::any> assigned;
    for (const auto& [key, element_row] : forced)
        assigned.emplace(key, element_row.output);
    std::vector<std::map<std::string, example>> assignments;
    for (size_t assignment = 0; assignment < assignment_count; ++assignment) {
        size_t remaining = assignment;
        std::map<std::string, example> listed;
        for (const std::string& key : unknown) {
            const std::any& value = values[remaining % values.size()];
            assigned.insert_or_assign(key, value);
            listed.emplace(key, example{.inputs = elements.at(key), .output = value});
            remaining /= values.size();
        }
        const std::optional<std::any> folded = fold_elements(row, row.folded, types, combiner, assigned);
        if (!folded.has_value() ||
            !compare_values_.compare_values(signature.return_type, folded.value(), row.output))
            continue;
        assignments.push_back(std::move(listed));
    }
    return assignments;
}

// The elements of every step a value takes, by the print of their inputs: the row's context, the step's fields and
// the base for each child.
RECURSION_SYNTHESIZER_TEMPLATE
void RECURSION_SYNTHESIZER::collect_elements(const folded_row& row, const std::any& folded,
                                             const std::vector<const type*>& types,
                                             std::map<std::string, std::vector<std::any>>& elements) const {
    const std::optional<recursion_value_split> split = split_value_.split_value(folded);
    if (!split.has_value()) return;
    std::vector<std::any> inputs = read_element_inputs(row, folded);
    elements.emplace(print_inputs(types, inputs), std::move(inputs));
    for (const std::any& child : split.value().children)
        collect_elements(row, child, types, elements);
}

// A value folded with each step's element taken from the assignment and combined with its children's outputs:
// combiner(element, combiner(r0, combiner(r1, ...))); nothing when the combiner fails.
RECURSION_SYNTHESIZER_TEMPLATE
std::optional<std::any> RECURSION_SYNTHESIZER::fold_elements(const folded_row& row, const std::any& folded,
                                                             const std::vector<const type*>& types,
                                                             const function_definition& combiner,
                                                             const std::map<std::string, std::any>& assigned) const {
    const std::optional<recursion_value_split> split = split_value_.split_value(folded);
    if (!split.has_value()) return row.base;
    std::vector<std::any> outputs;
    for (const std::any& child : split.value().children) {
        const std::optional<std::any> output = fold_elements(row, child, types, combiner, assigned);
        if (!output.has_value()) return std::nullopt;
        outputs.push_back(output.value());
    }
    std::any combined = outputs.back();
    for (size_t child = outputs.size() - 1; child > 0; --child) {
        std::vector<std::any> arguments{outputs[child - 1], combined};
        const std::optional<std::any> output = call_step(combiner, arguments);
        if (!output.has_value()) return std::nullopt;
        combined = output.value();
    }
    std::vector<std::any> arguments{assigned.at(print_inputs(types, read_element_inputs(row, folded))), combined};
    return call_step(combiner, arguments);
}

// A step's inputs on a value that splits, with each child's output the row's base.
RECURSION_SYNTHESIZER_TEMPLATE
std::vector<std::any> RECURSION_SYNTHESIZER::read_element_inputs(const folded_row& row, const std::any& folded) const {
    const recursion_value_split split = split_value_.split_value(folded).value();
    std::vector<std::any> inputs = row.context;
    inputs.insert(inputs.end(), split.fields.begin(), split.fields.end());
    for (size_t child = 0; child < split.children.size(); ++child)
        inputs.push_back(row.base);
    return inputs;
}

// The print of a step's inputs, its context and fields, as a key.
RECURSION_SYNTHESIZER_TEMPLATE
std::string RECURSION_SYNTHESIZER::print_inputs(const std::vector<const type*>& types,
                                               const std::vector<std::any>& inputs) const {
    std::string key;
    for (size_t argument = 0; argument + child_count_ < inputs.size(); ++argument)
        key += print_value_.print_value(types[argument], inputs[argument]) + "\x1f";
    return key;
}

// The step solved at each depth on the rows of values no deeper, each child folded by the step of the depth before,
// from the start, unless it already gives their outputs, or only at the deepest when not every depth is solved; the
// first that folds every row, or nothing when two rows give the step one input two outputs, a child does not fold,
// a step solved is no smaller than the size given, or no depth's step folds every row.
RECURSION_SYNTHESIZER_TEMPLATE
std::shared_ptr<const function_definition> RECURSION_SYNTHESIZER::induce_step(
    const function_signature& signature, const function_signature& step_signature,
    const std::vector<size_t>& captured, const std::vector<folded_row>& folded_rows,
    const definition_t& start, bool every_depth, size_t smaller_than) const {
    size_t deepest = 0;
    for (const folded_row& row : folded_rows)
        deepest = std::max(deepest, measure_depth(row.folded));
    definition_t step = start;
    const size_t first_depth = every_depth ? std::min<size_t>(2, deepest) : deepest;
    for (size_t depth = first_depth; depth <= std::min(deepest, max_inferred_depth_); ++depth) {
        std::map<std::string, example> step_rows;
        for (const folded_row& row : folded_rows) {
            const std::optional<recursion_value_split> split = split_value_.split_value(row.folded);
            if (!split.has_value() || measure_depth(row.folded) > depth) continue;
            std::vector<std::any> inputs = row.context;
            inputs.insert(inputs.end(), split.value().fields.begin(), split.value().fields.end());
            for (const std::any& child : split.value().children) {
                const std::optional<std::any> child_output = fold_value(*step, row.context, row.base, child);
                if (!child_output.has_value()) return nullptr;
                inputs.push_back(child_output.value());
            }
            std::string key;
            for (size_t argument = 0; argument < inputs.size(); ++argument)
                key += print_value_.print_value(step_signature.parameter_types[argument], inputs[argument]) + "\x1f";
            const auto [found, inserted] = step_rows.emplace(key, example{.inputs = inputs, .output = row.output});
            if (!inserted &&
                !compare_values_.compare_values(signature.return_type, found->second.output, row.output))
                return nullptr;
        }
        std::vector<example> rows;
        bool fitted = every_depth;
        for (const auto& [key, step_row] : step_rows) {
            rows.push_back(step_row);
            if (!fitted) continue;
            std::vector<std::any> arguments = step_row.inputs;
            const std::optional<std::any> output = call_step(*step, arguments);
            fitted = output.has_value() &&
                     compare_values_.compare_values(signature.return_type, output.value(), step_row.output);
        }
        if (fitted && depth < std::min(deepest, max_inferred_depth_)) continue;
        if (!fitted) step = solve_model_.solve(step_signature, rows, step_budget_);
        if (step == nullptr || count_size_.count_size(*step->expression) >= smaller_than) return nullptr;
        if (fold_rows(*step, captured, signature, folded_rows)) return step;
    }
    return nullptr;
}

// The element on a step's arguments with each child's output the base, combined by the combiner with the children's
// outputs folded by it too: combiner(element(c..., f..., base...), combiner(r0, combiner(r1, ...))).
RECURSION_SYNTHESIZER_TEMPLATE
std::shared_ptr<const function_definition> RECURSION_SYNTHESIZER::combine_step(
    const function_signature& step_signature, const definition_t& element, const definition_t& combiner,
    const term& base) const {
    const size_t named_count = step_signature.parameter_types.size() - child_count_;
    std::vector<term> arguments;
    for (size_t argument = 0; argument < named_count; ++argument)
        arguments.push_back(term{.content = term::param{.index = argument}});
    for (size_t child = 0; child < child_count_; ++child)
        arguments.push_back(base);
    term combined{.content = term::param{.index = step_signature.parameter_types.size() - 1}};
    for (size_t child = child_count_ - 1; child > 0; --child)
        combined = term{.content = term::call{
                            .definition = combiner,
                            .children = {term{.content = term::param{.index = named_count + child - 1}}, combined}}};
    combined = term{.content = term::call{
                        .definition = combiner,
                        .children = {term{.content = term::call{.definition = element,
                                                                .children = std::move(arguments)}},
                                     combined}}};
    return make_definition_.make_definition("combined",
                                            write_term_.write_term(step_signature.parameter_types, combined));
}

// The splits from a value down to its deepest value that does not split.
RECURSION_SYNTHESIZER_TEMPLATE
size_t RECURSION_SYNTHESIZER::measure_depth(const std::any& folded) const {
    const std::optional<recursion_value_split> split = split_value_.split_value(folded);
    if (!split.has_value()) return 0;
    size_t deepest = 0;
    for (const std::any& child : split.value().children)
        deepest = std::max(deepest, measure_depth(child));
    return deepest + 1;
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
    return call_step(step, arguments);
}

// The step's output on the arguments within the steps one step may take; nothing when it fails.
RECURSION_SYNTHESIZER_TEMPLATE
std::optional<std::any> RECURSION_SYNTHESIZER::call_step(const function_definition& step,
                                                         std::vector<std::any>& arguments) const {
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
