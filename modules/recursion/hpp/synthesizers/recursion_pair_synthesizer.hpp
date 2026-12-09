#ifndef RECURSION_PAIR_SYNTHESIZER_HPP
#define RECURSION_PAIR_SYNTHESIZER_HPP

#include <any>
#include <cstddef>
#include <memory>
#include <utility>
#include <vector>
#include "value_objects/evaluation.hpp"
#include "value_objects/example.hpp"
#include "value_objects/function_definition.hpp"
#include "value_objects/function_signature.hpp"
#include "value_objects/term.hpp"
#include "value_objects/type.hpp"

// Proposes a function over pairs fitted part by part: every pair input is read as its first and second parts, and a
// pair output is the pair of two cuts of their own, each fitted by the collector on the rows of its part. So a step
// carrying the last two values of a recurrence, (a, b) to (a + b, a), is pair(add(first(p), second(p)), first(p)).
// Each part is the first candidate the collector proposes; nothing when a part has none, or the signature has no
// pair.
template<typename ICollectCandidates, typename IInlineCall, typename IWriteTerm, typename IMakeDefinition>
struct recursion_pair_synthesizer {
    recursion_pair_synthesizer(ICollectCandidates& collect_candidates, IInlineCall& inline_call, IWriteTerm& write_term,
                     IMakeDefinition& make_definition, const type* pair_type, const type* part_type,
                     std::shared_ptr<const function_definition> make_pair,
                     std::shared_ptr<const function_definition> first,
                     std::shared_ptr<const function_definition> second);
    std::shared_ptr<const function_definition> synthesize(const function_signature& signature,
                                                          const std::vector<example>& rows) const;
private:
    using definition_t = std::shared_ptr<const function_definition>;

    definition_t fit_part(const function_signature& parted_signature, const std::vector<example>& parted_rows,
                          const definition_t& part) const;
    static std::any read_part(const definition_t& part, const std::any& paired);

    ICollectCandidates& collect_candidates_;
    IInlineCall& inline_call_;
    IWriteTerm& write_term_;
    IMakeDefinition& make_definition_;
    const type* pair_type_;
    const type* part_type_;
    definition_t make_pair_;
    definition_t first_;
    definition_t second_;
};

#define RECURSION_PAIR_SYNTHESIZER_TEMPLATE                                                                            \
    template<typename ICollectCandidates, typename IInlineCall, typename IWriteTerm, typename IMakeDefinition>
#define RECURSION_PAIR_SYNTHESIZER                                                                                     \
    recursion_pair_synthesizer<ICollectCandidates, IInlineCall, IWriteTerm, IMakeDefinition>

RECURSION_PAIR_SYNTHESIZER_TEMPLATE
RECURSION_PAIR_SYNTHESIZER::recursion_pair_synthesizer(ICollectCandidates& collect_candidates, IInlineCall& inline_call,
                                   IWriteTerm& write_term, IMakeDefinition& make_definition, const type* pair_type,
                                   const type* part_type, definition_t make_pair, definition_t first,
                                   definition_t second)
    : collect_candidates_(collect_candidates)
    , inline_call_(inline_call)
    , write_term_(write_term)
    , make_definition_(make_definition)
    , pair_type_(pair_type)
    , part_type_(part_type)
    , make_pair_(std::move(make_pair))
    , first_(std::move(first))
    , second_(std::move(second)) {}

RECURSION_PAIR_SYNTHESIZER_TEMPLATE
std::shared_ptr<const function_definition> RECURSION_PAIR_SYNTHESIZER::synthesize(const function_signature& signature,
                                                                        const std::vector<example>& rows) const {
    if (rows.empty()) return nullptr;
    const bool pairs_out = signature.return_type == pair_type_;
    function_signature parted_signature{.parameter_types = {}, .return_type = part_type_};
    std::vector<term> parts;
    for (size_t index = 0; index < signature.parameter_types.size(); ++index) {
        const term param{.content = term::param{.index = index}};
        if (signature.parameter_types[index] != pair_type_) {
            parted_signature.parameter_types.push_back(signature.parameter_types[index]);
            parts.push_back(param);
            continue;
        }
        parted_signature.parameter_types.push_back(part_type_);
        parted_signature.parameter_types.push_back(part_type_);
        parts.push_back(term{.content = term::call{.definition = first_, .children = {param}}});
        parts.push_back(term{.content = term::call{.definition = second_, .children = {param}}});
    }
    const bool pairs_in = parts.size() > signature.parameter_types.size();
    if (!pairs_in && !pairs_out) return nullptr;
    if (!pairs_out) parted_signature.return_type = signature.return_type;
    std::vector<example> parted_rows;
    for (const example& row : rows) {
        example parted{.inputs = {}, .output = row.output};
        for (size_t index = 0; index < signature.parameter_types.size(); ++index) {
            if (signature.parameter_types[index] != pair_type_) {
                parted.inputs.push_back(row.inputs[index]);
                continue;
            }
            parted.inputs.push_back(read_part(first_, row.inputs[index]));
            parted.inputs.push_back(read_part(second_, row.inputs[index]));
        }
        parted_rows.push_back(std::move(parted));
    }
    if (!pairs_out) {
        const definition_t whole = fit_part(parted_signature, parted_rows, nullptr);
        if (whole == nullptr) return nullptr;
        return make_definition_.make_definition(
            "parted", write_term_.write_term(signature.parameter_types, inline_call_.inline_call(whole, parts)));
    }
    const definition_t first_part = fit_part(parted_signature, parted_rows, first_);
    if (first_part == nullptr) return nullptr;
    const definition_t second_part = fit_part(parted_signature, parted_rows, second_);
    if (second_part == nullptr) return nullptr;
    const term paired{.content = term::call{.definition = make_pair_,
                                            .children = {inline_call_.inline_call(first_part, parts),
                                                         inline_call_.inline_call(second_part, parts)}}};
    return make_definition_.make_definition("paired", write_term_.write_term(signature.parameter_types, paired));
}

// The first candidate the collector proposes on the rows, their outputs read through the part when there is one.
RECURSION_PAIR_SYNTHESIZER_TEMPLATE
std::shared_ptr<const function_definition> RECURSION_PAIR_SYNTHESIZER::fit_part(
    const function_signature& parted_signature,
                                                                      const std::vector<example>& parted_rows,
                                                                      const definition_t& part) const {
    std::vector<example> part_rows = parted_rows;
    if (part != nullptr)
        for (example& part_row : part_rows)
            part_row.output = read_part(part, part_row.output);
    const std::vector<definition_t> candidates = collect_candidates_.collect_candidates(parted_signature, part_rows);
    return candidates.empty() ? nullptr : candidates.front();
}

// One part of a pair, read by running the part's primitive on it.
RECURSION_PAIR_SYNTHESIZER_TEMPLATE
std::any RECURSION_PAIR_SYNTHESIZER::read_part(const definition_t& part, const std::any& paired) {
    record scratch{.output = {}, .steps = 0, .evaluations = {}};
    size_t remaining_steps = 1;
    return part->callable(scratch, remaining_steps, &paired);
}

#undef RECURSION_PAIR_SYNTHESIZER_TEMPLATE
#undef RECURSION_PAIR_SYNTHESIZER

#endif
