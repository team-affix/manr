#ifndef RECURSION_HISTORY_SYNTHESIZER_HPP
#define RECURSION_HISTORY_SYNTHESIZER_HPP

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
#include "value_objects/example.hpp"
#include "value_objects/function_definition.hpp"
#include "value_objects/function_signature.hpp"
#include "value_objects/term.hpp"
#include "value_objects/type.hpp"
#include "value_objects/recursion_value_split.hpp"

// The most outputs tried as the one before the first, unless the caller says otherwise.
inline constexpr size_t k_recursion_default_max_unknowns = 4;

// Proposes first(F(...)) for a function f of a value of a recursive type whose values split into one child (a list,
// a count), where F carries the last two outputs: F(x) = pair(f(x), f(child of x)). A recurrence on the two before,
// Fibonacci's f(n) = f(n − 1) + f(n − 2), is no fold of f, but it is one of F, whose step is a cut over pairs. F's
// rows are read off f's: a row whose child is a row gives the pair of their outputs, and a value that does not split
// gives its output paired with an unknown, the output before the first, tried as each of the first outputs seen, in
// the rows' order, up to the most unknowns. F is proposed by the recursion cut on its rows; of the unknowns that give
// one, the smallest model is kept.
template<typename ISynthesizeFolded, typename ISplitValue, typename IPrintValue, typename ICountSize,
         typename IInlineCall, typename IWriteTerm, typename IMakeDefinition>
struct recursion_history_synthesizer {
    recursion_history_synthesizer(ISynthesizeFolded& synthesize_folded, ISplitValue& split_value,
                                  IPrintValue& print_value,
                        ICountSize& count_size, IInlineCall& inline_call, IWriteTerm& write_term,
                        IMakeDefinition& make_definition, const type* recursive_type, const type* part_type,
                        const type* pair_type, std::shared_ptr<const function_definition> make_pair,
                        std::shared_ptr<const function_definition> first,
                        size_t max_unknowns = k_recursion_default_max_unknowns);
    std::shared_ptr<const function_definition> synthesize(const function_signature& signature,
                                                          const std::vector<example>& rows) const;
private:
    using definition_t = std::shared_ptr<const function_definition>;

    definition_t synthesize_at(const function_signature& signature, const std::vector<example>& rows,
                               size_t position) const;
    std::string print_row(const function_signature& signature, const std::vector<std::any>& inputs) const;
    std::any make_pair(const std::any& current, const std::any& previous) const;

    ISynthesizeFolded& synthesize_folded_;
    ISplitValue& split_value_;
    IPrintValue& print_value_;
    ICountSize& count_size_;
    IInlineCall& inline_call_;
    IWriteTerm& write_term_;
    IMakeDefinition& make_definition_;
    const type* recursive_type_;
    const type* part_type_;
    const type* pair_type_;
    definition_t make_pair_;
    definition_t first_;
    size_t max_unknowns_;
};

#define RECURSION_HISTORY_SYNTHESIZER_TEMPLATE                                                                         \
    template<typename ISynthesizeFolded, typename ISplitValue, typename IPrintValue, typename ICountSize,              \
             typename IInlineCall, typename IWriteTerm, typename IMakeDefinition>
#define RECURSION_HISTORY_SYNTHESIZER                                                                                  \
    recursion_history_synthesizer<ISynthesizeFolded, ISplitValue, IPrintValue, ICountSize, IInlineCall, IWriteTerm,    \
                        IMakeDefinition>

RECURSION_HISTORY_SYNTHESIZER_TEMPLATE
RECURSION_HISTORY_SYNTHESIZER::recursion_history_synthesizer(ISynthesizeFolded& synthesize_folded,
                                                             ISplitValue& split_value,
                                         IPrintValue& print_value, ICountSize& count_size, IInlineCall& inline_call,
                                         IWriteTerm& write_term, IMakeDefinition& make_definition,
                                         const type* recursive_type, const type* part_type, const type* pair_type,
                                         definition_t make_pair, definition_t first, size_t max_unknowns)
    : synthesize_folded_(synthesize_folded)
    , split_value_(split_value)
    , print_value_(print_value)
    , count_size_(count_size)
    , inline_call_(inline_call)
    , write_term_(write_term)
    , make_definition_(make_definition)
    , recursive_type_(recursive_type)
    , part_type_(part_type)
    , pair_type_(pair_type)
    , make_pair_(std::move(make_pair))
    , first_(std::move(first))
    , max_unknowns_(max_unknowns) {}

RECURSION_HISTORY_SYNTHESIZER_TEMPLATE
std::shared_ptr<const function_definition> RECURSION_HISTORY_SYNTHESIZER::synthesize(
    const function_signature& signature,
                                                                           const std::vector<example>& rows) const {
    if (signature.return_type != part_type_ || rows.empty()) return nullptr;
    for (size_t position = 0; position < signature.parameter_types.size(); ++position) {
        if (signature.parameter_types[position] != recursive_type_) continue;
        const definition_t found = synthesize_at(signature, rows, position);
        if (found != nullptr) return found;
    }
    return nullptr;
}

// The smallest first(F(...)) over the value at the position, of every unknown that gives an F.
RECURSION_HISTORY_SYNTHESIZER_TEMPLATE
std::shared_ptr<const function_definition> RECURSION_HISTORY_SYNTHESIZER::synthesize_at(
    const function_signature& signature,
                                                                              const std::vector<example>& rows,
                                                                              size_t position) const {
    std::map<std::string, std::any> outputs;
    std::set<std::string> seen;
    std::vector<std::any> unknowns;
    for (const example& row : rows) {
        outputs.emplace(print_row(signature, row.inputs), row.output);
        const bool unseen = seen.insert(print_value_.print_value(part_type_, row.output)).second;
        if (unseen && unknowns.size() < max_unknowns_) unknowns.push_back(row.output);
    }
    function_signature widened = signature;
    widened.return_type = pair_type_;
    std::vector<term> params;
    for (size_t index = 0; index < signature.parameter_types.size(); ++index)
        params.push_back(term{.content = term::param{.index = index}});
    definition_t smallest;
    size_t smallest_size = 0;
    for (const std::any& unknown : unknowns) {
        std::vector<example> widened_rows;
        for (const example& row : rows) {
            const std::optional<recursion_value_split> split = split_value_.split_value(row.inputs[position]);
            if (!split.has_value()) {
                widened_rows.push_back(example{.inputs = row.inputs, .output = make_pair(row.output, unknown)});
                continue;
            }
            if (split.value().children.size() != 1) return nullptr;
            std::vector<std::any> child_inputs = row.inputs;
            child_inputs[position] = split.value().children.front();
            const auto previous = outputs.find(print_row(signature, child_inputs));
            if (previous == outputs.end()) continue;
            widened_rows.push_back(example{.inputs = row.inputs, .output = make_pair(row.output, previous->second)});
        }
        const definition_t folded = synthesize_folded_.synthesize(widened, widened_rows);
        if (folded == nullptr) continue;
        const term remembered{.content = term::call{.definition = first_,
                                                    .children = {inline_call_.inline_call(folded, params)}}};
        const definition_t made =
            make_definition_.make_definition("remembered", write_term_.write_term(signature.parameter_types,
                                                                                  remembered));
        const size_t size = count_size_.count_size(*made->expression);
        if (smallest != nullptr && size >= smallest_size) continue;
        smallest = made;
        smallest_size = size;
    }
    return smallest;
}

// The print of a row's inputs, which names it.
RECURSION_HISTORY_SYNTHESIZER_TEMPLATE
std::string RECURSION_HISTORY_SYNTHESIZER::print_row(const function_signature& signature,
                                           const std::vector<std::any>& inputs) const {
    std::string printed;
    for (size_t index = 0; index < inputs.size(); ++index)
        printed += print_value_.print_value(signature.parameter_types[index], inputs[index]) + "\x1e";
    return printed;
}

// The pair of two outputs, made by running the pair's primitive on them.
RECURSION_HISTORY_SYNTHESIZER_TEMPLATE
std::any RECURSION_HISTORY_SYNTHESIZER::make_pair(const std::any& current, const std::any& previous) const {
    const std::any parts[] = {current, previous};
    record scratch{.output = {}, .steps = 0, .evaluations = {}};
    size_t remaining_steps = 1;
    return make_pair_->callable(scratch, remaining_steps, parts);
}

#undef RECURSION_HISTORY_SYNTHESIZER_TEMPLATE
#undef RECURSION_HISTORY_SYNTHESIZER

#endif
