#ifndef TREE_FOLD_SYNTHESIZER_HPP
#define TREE_FOLD_SYNTHESIZER_HPP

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
#include "value_objects/integer_tree.hpp"
#include "value_objects/term.hpp"
#include "value_objects/type.hpp"

// The steps one fold step may take, unless the caller says otherwise.
inline constexpr size_t k_tree_default_steps_per_call = 1000;

// Proposes fold(step, base, t) for a function of one tree: the recursion cut. A table on trees is redrawn as one
// step per node, step(value, fold(left), fold(right)), and the step is a cut of its own. The base is the empty tree's
// output. The step's rows are the inputs it is seen to take while the data is folded: a node whose subtrees' outputs
// are known gives the step its value and those outputs, and its own output when it is a row; a node that is no row
// takes its output from a step row already seen with the same inputs. Rows are read until none is added.
//
// The step is keyed first on all its arguments, then on the fewest that still give one output per key, the outputs
// of the subtrees before the value. On each key it is every candidate the collector proposes on its rows, then the
// table of its rows, a lookup the case laws then reduce like any table; a step on fewer arguments hands them to it.
// It is kept only when folding every row's tree gives its output.
template<typename ICollectCandidates, typename ISynthesizeLookup, typename IPrintValue, typename ICompareValues,
         typename IMakeLiteral, typename IWriteTerm, typename IMakeDefinition>
struct tree_fold_synthesizer {
    tree_fold_synthesizer(ICollectCandidates& collect_candidates, ISynthesizeLookup& synthesize_lookup,
                          IPrintValue& print_value, ICompareValues& compare_values, IMakeLiteral& make_literal,
                          IWriteTerm& write_term, IMakeDefinition& make_definition, const type* integer_type,
                          const type* tree_type,
                          std::map<const type*, std::shared_ptr<const function_definition>> folds,
                          size_t steps_per_call = k_tree_default_steps_per_call);
    std::shared_ptr<const function_definition> synthesize(const function_signature& signature,
                                                          const std::vector<example>& rows) const;
private:
    using definition_t = std::shared_ptr<const function_definition>;
    // What is known while the data is folded: each row tree's output, by its print, and the step rows seen so far,
    // by the print of the arguments they are keyed on.
    struct learning {
        std::map<std::string, std::any> outputs;
        std::map<std::string, example> steps;
        bool conflicting;
    };

    std::optional<std::vector<example>> learn_steps(const function_signature& signature,
                                                    const std::vector<example>& rows, const std::any& base,
                                                    const std::vector<size_t>& kept) const;
    std::optional<std::any> learn_tree(const function_signature& signature, const std::any& base,
                                       const std::vector<size_t>& kept, const integer_tree& folded,
                                       learning& learned) const;
    bool fold_rows(const definition_t& step, const std::any& base, const function_signature& signature,
                   const std::vector<example>& rows) const;
    std::optional<std::any> fold_tree(const function_definition& step, const std::any& base,
                                      const integer_tree& folded) const;
    definition_t write_step(const function_signature& step_signature, const std::vector<size_t>& kept,
                            const definition_t& inner) const;
    definition_t write_fold(const function_signature& signature, const definition_t& step,
                            const std::any& base) const;

    ICollectCandidates& collect_candidates_;
    ISynthesizeLookup& synthesize_lookup_;
    IPrintValue& print_value_;
    ICompareValues& compare_values_;
    IMakeLiteral& make_literal_;
    IWriteTerm& write_term_;
    IMakeDefinition& make_definition_;
    const type* integer_type_;
    const type* tree_type_;
    std::map<const type*, definition_t> folds_;
    size_t steps_per_call_;
};

#define TREE_FOLD_SYNTHESIZER_TEMPLATE                                                                              \
    template<typename ICollectCandidates, typename ISynthesizeLookup, typename IPrintValue, typename ICompareValues, \
             typename IMakeLiteral, typename IWriteTerm, typename IMakeDefinition>
#define TREE_FOLD_SYNTHESIZER                                                                                       \
    tree_fold_synthesizer<ICollectCandidates, ISynthesizeLookup, IPrintValue, ICompareValues, IMakeLiteral,         \
                          IWriteTerm, IMakeDefinition>

TREE_FOLD_SYNTHESIZER_TEMPLATE
TREE_FOLD_SYNTHESIZER::tree_fold_synthesizer(ICollectCandidates& collect_candidates,
                                             ISynthesizeLookup& synthesize_lookup, IPrintValue& print_value,
                                             ICompareValues& compare_values, IMakeLiteral& make_literal,
                                             IWriteTerm& write_term, IMakeDefinition& make_definition,
                                             const type* integer_type, const type* tree_type,
                                             std::map<const type*, definition_t> folds, size_t steps_per_call)
    : collect_candidates_(collect_candidates)
    , synthesize_lookup_(synthesize_lookup)
    , print_value_(print_value)
    , compare_values_(compare_values)
    , make_literal_(make_literal)
    , write_term_(write_term)
    , make_definition_(make_definition)
    , integer_type_(integer_type)
    , tree_type_(tree_type)
    , folds_(std::move(folds))
    , steps_per_call_(steps_per_call) {}

TREE_FOLD_SYNTHESIZER_TEMPLATE
std::shared_ptr<const function_definition> TREE_FOLD_SYNTHESIZER::synthesize(const function_signature& signature,
                                                                             const std::vector<example>& rows) const {
    const bool of_one_tree = signature.parameter_types.size() == 1 && signature.parameter_types.front() == tree_type_;
    if (!of_one_tree || !folds_.contains(signature.return_type)) return nullptr;
    const integer_tree empty{.node = nullptr};
    const std::string empty_printed = print_value_.print_value(tree_type_, std::any(empty));
    std::optional<std::any> base;
    for (const example& row : rows)
        if (print_value_.print_value(tree_type_, row.inputs.front()) == empty_printed) base = row.output;
    if (!base.has_value()) return nullptr;
    const function_signature step_signature{
        .parameter_types = {integer_type_, signature.return_type, signature.return_type},
        .return_type = signature.return_type};
    const std::vector<std::vector<size_t>> keys{{0, 1, 2}, {1}, {2}, {0}, {1, 2}, {0, 1}, {0, 2}};
    for (const std::vector<size_t>& kept : keys) {
        const std::optional<std::vector<example>> step_rows = learn_steps(signature, rows, base.value(), kept);
        if (!step_rows.has_value() || step_rows.value().empty()) continue;
        function_signature kept_signature{.parameter_types = {}, .return_type = signature.return_type};
        for (const size_t argument : kept)
            kept_signature.parameter_types.push_back(step_signature.parameter_types[argument]);
        std::vector<definition_t> inners = collect_candidates_.collect_candidates(kept_signature, step_rows.value());
        const definition_t table = synthesize_lookup_.synthesize(kept_signature, step_rows.value());
        if (table != nullptr) inners.push_back(table);
        for (const definition_t& inner : inners) {
            const definition_t step = kept.size() == 3 ? inner : write_step(step_signature, kept, inner);
            if (fold_rows(step, base.value(), signature, rows)) return write_fold(signature, step, base.value());
        }
    }
    return nullptr;
}

// The step rows seen while every row's tree is folded, keyed on the kept arguments and read until none is added;
// nothing when two give one key two outputs.
TREE_FOLD_SYNTHESIZER_TEMPLATE
std::optional<std::vector<example>> TREE_FOLD_SYNTHESIZER::learn_steps(const function_signature& signature,
                                                                       const std::vector<example>& rows,
                                                                       const std::any& base,
                                                                       const std::vector<size_t>& kept) const {
    learning learned{.outputs = {}, .steps = {}, .conflicting = false};
    for (const example& row : rows)
        learned.outputs.emplace(print_value_.print_value(tree_type_, row.inputs.front()), row.output);
    size_t seen = 0;
    do {
        seen = learned.steps.size();
        for (const example& row : rows)
            learn_tree(signature, base, kept, std::any_cast<const integer_tree&>(row.inputs.front()), learned);
        if (learned.conflicting) return std::nullopt;
    } while (learned.steps.size() > seen);
    std::vector<example> step_rows;
    for (const auto& [key, step_row] : learned.steps)
        step_rows.push_back(step_row);
    return step_rows;
}

// A tree's output: the base for the empty tree, its row's output, or the output of a step row seen with its inputs;
// nothing when it is none of these. A node whose subtrees' outputs are known and whose own output is known adds the
// step row it gives.
TREE_FOLD_SYNTHESIZER_TEMPLATE
std::optional<std::any> TREE_FOLD_SYNTHESIZER::learn_tree(const function_signature& signature, const std::any& base,
                                                          const std::vector<size_t>& kept,
                                                          const integer_tree& folded, learning& learned) const {
    if (folded.node == nullptr) return base;
    const std::optional<std::any> left = learn_tree(signature, base, kept, folded.node->left, learned);
    const std::optional<std::any> right = learn_tree(signature, base, kept, folded.node->right, learned);
    const auto known = learned.outputs.find(print_value_.print_value(tree_type_, std::any(folded)));
    const std::optional<std::any> output =
        known == learned.outputs.end() ? std::nullopt : std::optional<std::any>(known->second);
    if (!left.has_value() || !right.has_value()) return output;
    const std::vector<std::any> arguments{std::any(folded.node->value), left.value(), right.value()};
    const std::vector<const type*> argument_types{integer_type_, signature.return_type, signature.return_type};
    std::string key;
    std::vector<std::any> inputs;
    for (const size_t argument : kept) {
        key += print_value_.print_value(argument_types[argument], arguments[argument]) + "\x1f";
        inputs.push_back(arguments[argument]);
    }
    const auto step = learned.steps.find(key);
    if (step == learned.steps.end()) {
        if (output.has_value())
            learned.steps.emplace(key, example{.inputs = std::move(inputs), .output = output.value()});
        return output;
    }
    if (output.has_value() &&
        !compare_values_.compare_values(signature.return_type, step->second.output, output.value()))
        learned.conflicting = true;
    return step->second.output;
}

// Whether folding the step from the base over every row's tree gives the row's output.
TREE_FOLD_SYNTHESIZER_TEMPLATE
bool TREE_FOLD_SYNTHESIZER::fold_rows(const definition_t& step, const std::any& base,
                                      const function_signature& signature, const std::vector<example>& rows) const {
    for (const example& row : rows) {
        const std::optional<std::any> folded =
            fold_tree(*step, base, std::any_cast<const integer_tree&>(row.inputs.front()));
        if (!folded.has_value()) return false;
        if (!compare_values_.compare_values(signature.return_type, folded.value(), row.output)) return false;
    }
    return true;
}

// The fold of the step from the base over a tree; nothing when a step fails.
TREE_FOLD_SYNTHESIZER_TEMPLATE
std::optional<std::any> TREE_FOLD_SYNTHESIZER::fold_tree(const function_definition& step, const std::any& base,
                                                         const integer_tree& folded) const {
    if (folded.node == nullptr) return base;
    const std::optional<std::any> left = fold_tree(step, base, folded.node->left);
    if (!left.has_value()) return std::nullopt;
    const std::optional<std::any> right = fold_tree(step, base, folded.node->right);
    if (!right.has_value()) return std::nullopt;
    const std::any arguments[] = {std::any(folded.node->value), left.value(), right.value()};
    record scratch{.output = {}, .steps = 0, .evaluations = {}};
    size_t remaining_steps = steps_per_call_;
    try {
        return step.callable(scratch, remaining_steps, arguments);
    } catch (const evaluation_failure&) {
        return std::nullopt;
    }
}

// The step that hands the kept arguments to the inner definition and ignores the rest.
TREE_FOLD_SYNTHESIZER_TEMPLATE
std::shared_ptr<const function_definition> TREE_FOLD_SYNTHESIZER::write_step(const function_signature& step_signature,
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
TREE_FOLD_SYNTHESIZER_TEMPLATE
std::shared_ptr<const function_definition> TREE_FOLD_SYNTHESIZER::write_fold(const function_signature& signature,
                                                                             const definition_t& step,
                                                                             const std::any& base) const {
    const term folded{.content = term::call{
                          .definition = folds_.at(signature.return_type),
                          .children = {term{.content = term::reference{.definition = step}},
                                       term{.content = term::call{.definition = make_literal_.make_literal(
                                                                      signature.return_type, base),
                                                                  .children = {}}},
                                       term{.content = term::param{.index = 0}}}}};
    return make_definition_.make_definition("folded", write_term_.write_term(signature.parameter_types, folded));
}

#undef TREE_FOLD_SYNTHESIZER_TEMPLATE
#undef TREE_FOLD_SYNTHESIZER

#endif
