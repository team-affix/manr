#ifndef LIST_FOLD_SYNTHESIZER_HPP
#define LIST_FOLD_SYNTHESIZER_HPP

#include <any>
#include <cstddef>
#include <memory>
#include <utility>
#include <vector>
#include "value_objects/default_banked_term.hpp"
#include "value_objects/evaluation.hpp"
#include "value_objects/evaluation_failure.hpp"
#include "value_objects/example.hpp"
#include "value_objects/function_definition.hpp"
#include "value_objects/function_signature.hpp"
#include "value_objects/integer_list.hpp"
#include "value_objects/term.hpp"
#include "value_objects/type.hpp"

// The steps one fold step may take, unless the caller says otherwise.
inline constexpr size_t k_list_default_steps_per_call = 1000;

// The largest enumerated step tried, unless the caller says otherwise.
inline constexpr size_t k_list_default_max_step_size = 5;

// Proposes fold(step, start, xs) for a list input xs and an integer output, with the first step and start that give
// every row's output: first every step from a set of binary integer definitions, then every enumerated term over the
// accumulator and the element, written as a helper; every start from a set of integers. Enumerated steps are told
// apart on a small grid of accumulators and elements.
template<typename IEnumerateTerms, typename IMakeLiteral, typename IWriteTerm, typename IMakeDefinition>
struct list_fold_synthesizer {
    list_fold_synthesizer(IEnumerateTerms& enumerate_terms, IMakeLiteral& make_literal, IWriteTerm& write_term,
                          IMakeDefinition& make_definition, const type* integer_type, const type* list_type,
                          std::shared_ptr<const function_definition> fold,
                          std::vector<std::shared_ptr<const function_definition>> steps, std::vector<integer> starts,
                          size_t steps_per_call = k_list_default_steps_per_call,
                          size_t max_step_size = k_list_default_max_step_size);
    std::shared_ptr<const function_definition> synthesize(const function_signature& signature,
                                                          const std::vector<example>& rows) const;
private:
    bool fold_rows(const function_definition& step, const integer& start, size_t column,
                   const std::vector<example>& rows) const;
    std::shared_ptr<const function_definition> write_fold(const function_signature& signature,
                                                          std::shared_ptr<const function_definition> step,
                                                          const integer& start, size_t column) const;

    IEnumerateTerms& enumerate_terms_;
    IMakeLiteral& make_literal_;
    IWriteTerm& write_term_;
    IMakeDefinition& make_definition_;
    const type* integer_type_;
    const type* list_type_;
    std::shared_ptr<const function_definition> fold_;
    std::vector<std::shared_ptr<const function_definition>> steps_;
    std::vector<integer> starts_;
    size_t steps_per_call_;
    size_t max_step_size_;
};

#define LIST_FOLD_SYNTHESIZER_TEMPLATE                                                                                 \
    template<typename IEnumerateTerms, typename IMakeLiteral, typename IWriteTerm, typename IMakeDefinition>
#define LIST_FOLD_SYNTHESIZER list_fold_synthesizer<IEnumerateTerms, IMakeLiteral, IWriteTerm, IMakeDefinition>

LIST_FOLD_SYNTHESIZER_TEMPLATE
LIST_FOLD_SYNTHESIZER::list_fold_synthesizer(IEnumerateTerms& enumerate_terms, IMakeLiteral& make_literal,
                                             IWriteTerm& write_term, IMakeDefinition& make_definition,
                                             const type* integer_type, const type* list_type,
                                             std::shared_ptr<const function_definition> fold,
                                             std::vector<std::shared_ptr<const function_definition>> steps,
                                             std::vector<integer> starts, size_t steps_per_call, size_t max_step_size)
    : enumerate_terms_(enumerate_terms)
    , make_literal_(make_literal)
    , write_term_(write_term)
    , make_definition_(make_definition)
    , integer_type_(integer_type)
    , list_type_(list_type)
    , fold_(std::move(fold))
    , steps_(std::move(steps))
    , starts_(std::move(starts))
    , steps_per_call_(steps_per_call)
    , max_step_size_(max_step_size) {}

LIST_FOLD_SYNTHESIZER_TEMPLATE
std::shared_ptr<const function_definition> LIST_FOLD_SYNTHESIZER::synthesize(const function_signature& signature,
                                                                             const std::vector<example>& rows) const {
    if (rows.empty() || signature.return_type != integer_type_) return nullptr;
    std::vector<size_t> columns;
    for (size_t column = 0; column < signature.parameter_types.size(); ++column)
        if (signature.parameter_types[column] == list_type_) columns.push_back(column);
    for (const size_t column : columns)
        for (const std::shared_ptr<const function_definition>& step : steps_)
            for (const integer& start : starts_)
                if (fold_rows(*step, start, column, rows)) return write_fold(signature, step, start, column);
    if (columns.empty()) return nullptr;
    const std::vector<const type*> step_types{integer_type_, integer_type_};
    std::vector<std::vector<std::any>> grid;
    for (int accumulator = -3; accumulator <= 3; ++accumulator)
        for (int element = -3; element <= 3; ++element)
            grid.push_back({std::any(integer(accumulator)), std::any(integer(element))});
    const std::shared_ptr<const std::vector<default_banked_term>> kept_bank =
        enumerate_terms_.enumerate_terms(step_types, grid);
    for (const default_banked_term& kept : *kept_bank) {
        if (kept.value_type != integer_type_ || kept.size < 3 || kept.size > max_step_size_) continue;
        const std::shared_ptr<const function_definition> step =
            make_definition_.make_definition("step", write_term_.write_term(step_types, kept.built));
        for (const size_t column : columns)
            for (const integer& start : starts_)
                if (fold_rows(*step, start, column, rows)) return write_fold(signature, step, start, column);
    }
    return nullptr;
}

// The fold of a step from a start over a list input, as a definition over the signature.
LIST_FOLD_SYNTHESIZER_TEMPLATE
std::shared_ptr<const function_definition> LIST_FOLD_SYNTHESIZER::write_fold(
    const function_signature& signature, std::shared_ptr<const function_definition> step, const integer& start,
    size_t column) const {
    term literal{.content = term::call{.definition = make_literal_.make_literal(integer_type_, std::any(start)),
                                       .children = {}}};
    const term folded{.content = term::call{.definition = fold_,
                                            .children = {term{.content = term::reference{.definition = step}},
                                                         std::move(literal),
                                                         term{.content = term::param{.index = column}}}}};
    return make_definition_.make_definition("folded", write_term_.write_term(signature.parameter_types, folded));
}

// Whether folding the step from the start over the column's list gives every row's output.
LIST_FOLD_SYNTHESIZER_TEMPLATE
bool LIST_FOLD_SYNTHESIZER::fold_rows(const function_definition& step, const integer& start, size_t column,
                                      const std::vector<example>& rows) const {
    for (const example& row : rows) {
        std::any folded = start;
        for (const integer& element : std::any_cast<const integer_list&>(row.inputs[column])) {
            const std::any arguments[] = {folded, std::any(element)};
            record scratch{.output = {}, .steps = 0, .evaluations = {}};
            size_t remaining_steps = steps_per_call_;
            try {
                folded = step.callable(scratch, remaining_steps, arguments);
            } catch (const evaluation_failure&) {
                return false;
            }
        }
        if (std::any_cast<const integer&>(folded) != std::any_cast<const integer&>(row.output)) return false;
    }
    return true;
}

#undef LIST_FOLD_SYNTHESIZER_TEMPLATE
#undef LIST_FOLD_SYNTHESIZER

#endif
