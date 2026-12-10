#ifndef DEFAULT_TERM_ENUMERATOR_HPP
#define DEFAULT_TERM_ENUMERATOR_HPP

#include <any>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <string>
#include <typeindex>
#include <unordered_set>
#include <utility>
#include <variant>
#include <vector>
#include "value_objects/default_banked_term.hpp"
#include "value_objects/evaluation.hpp"
#include "value_objects/evaluation_failure.hpp"
#include "value_objects/function_definition.hpp"
#include "value_objects/function_signature.hpp"
#include "value_objects/function_value.hpp"
#include "value_objects/term.hpp"
#include "value_objects/type.hpp"

// The largest term enumerated, the most terms kept, and the steps one call may take, unless the caller says
// otherwise.
inline constexpr size_t k_default_default_max_term_size = 7;
inline constexpr size_t k_default_default_max_terms = 4000;
inline constexpr size_t k_default_default_steps_per_call = 1000;

// Enumerates the terms over some inputs bottom up, smallest first: every term of size 1 (the inputs and the
// vocabulary's nullary definitions), then of size 2, and so on, built from smaller ones. Two terms of one type that
// give the same values on every input row are one term: only the first, the smallest, is kept. The referenced
// definitions are terms too, as function values, of the size the measurer gives: the size a reference adds to a model
// (one more than its body's nodes, so that fold(add, 0, xs) is a term of size 4). Function values are never compared,
// so each reference is kept as it is, and does not count against the most terms kept.
template<typename IPrintValue, typename IMeasureReference>
struct default_term_enumerator {
    default_term_enumerator(IPrintValue& print_value, IMeasureReference& measure_reference,
                    std::vector<std::shared_ptr<const function_definition>> vocabulary,
                    std::vector<std::shared_ptr<const function_definition>> referenced,
                    size_t max_term_size = k_default_default_max_term_size,
                    size_t max_terms = k_default_default_max_terms,
                    size_t steps_per_call = k_default_default_steps_per_call);
    std::shared_ptr<const std::vector<default_banked_term>> enumerate_terms(const std::vector<const type*>& parameter_types,
                                                                     const std::vector<std::vector<std::any>>& inputs)
        const;
private:
    struct search {
        const std::vector<std::vector<std::any>>& inputs;
        std::vector<std::vector<default_banked_term>> bank;
        std::unordered_set<std::string> seen;
        size_t size;
        size_t kept;
    };

    void keep_term(search& state, default_banked_term kept) const;
    void combine_arguments(search& state, const std::shared_ptr<const function_definition>& applied,
                           size_t remaining, std::vector<const default_banked_term*>& chosen) const;

    IPrintValue& print_value_;
    IMeasureReference& measure_reference_;
    std::vector<std::shared_ptr<const function_definition>> vocabulary_;
    std::vector<std::shared_ptr<const function_definition>> referenced_;
    size_t max_term_size_;
    size_t max_terms_;
    size_t steps_per_call_;
};

#define DEFAULT_TERM_ENUMERATOR_TEMPLATE template<typename IPrintValue, typename IMeasureReference>
#define DEFAULT_TERM_ENUMERATOR default_term_enumerator<IPrintValue, IMeasureReference>

DEFAULT_TERM_ENUMERATOR_TEMPLATE
DEFAULT_TERM_ENUMERATOR::default_term_enumerator(IPrintValue& print_value, IMeasureReference& measure_reference,
                                 std::vector<std::shared_ptr<const function_definition>> vocabulary,
                                 std::vector<std::shared_ptr<const function_definition>> referenced,
                                 size_t max_term_size, size_t max_terms, size_t steps_per_call)
    : print_value_(print_value)
    , measure_reference_(measure_reference)
    , vocabulary_(std::move(vocabulary))
    , referenced_(std::move(referenced))
    , max_term_size_(max_term_size)
    , max_terms_(max_terms)
    , steps_per_call_(steps_per_call) {}

DEFAULT_TERM_ENUMERATOR_TEMPLATE
std::shared_ptr<const std::vector<default_banked_term>> DEFAULT_TERM_ENUMERATOR::enumerate_terms(
    const std::vector<const type*>& parameter_types, const std::vector<std::vector<std::any>>& inputs) const {
    search state{.inputs = inputs,
                 .bank = std::vector<std::vector<default_banked_term>>(max_term_size_ + 1),
                 .seen = {},
                 .size = 1,
                 .kept = 0};
    for (size_t index = 0; index < parameter_types.size(); ++index) {
        if (!std::holds_alternative<std::type_index>(parameter_types[index]->content)) continue;
        std::vector<std::any> values;
        for (const std::vector<std::any>& row : inputs)
            values.push_back(row[index]);
        keep_term(state, default_banked_term{.built = term{.content = term::param{.index = index}},
                                     .value_type = parameter_types[index],
                                     .values = std::move(values),
                                     .size = 1});
    }
    for (const std::shared_ptr<const function_definition>& definition : referenced_) {
        const std::vector<std::any> values(inputs.size(), std::any(function_value{.definition = definition,
                                                                                  .captured = {}}));
        const size_t size = measure_reference_.measure_reference(*definition);
        if (size > max_term_size_) continue;
        term built{.content = term::reference{.definition = definition}};
        state.bank[size].push_back(default_banked_term{.built = std::move(built),
                                               .value_type = definition->function_type,
                                               .values = values,
                                               .size = size});
    }
    for (; state.size <= max_term_size_ && state.kept < max_terms_; ++state.size) {
        for (const std::shared_ptr<const function_definition>& applied : vocabulary_) {
            std::vector<const default_banked_term*> chosen;
            combine_arguments(state, applied, state.size - 1, chosen);
        }
    }
    std::vector<default_banked_term> terms;
    for (std::vector<default_banked_term>& sized : state.bank)
        for (default_banked_term& kept : sized)
            terms.push_back(std::move(kept));
    return std::make_shared<const std::vector<default_banked_term>>(std::move(terms));
}

// Keeps a term unless a smaller one of its type already gives the same values.
DEFAULT_TERM_ENUMERATOR_TEMPLATE
void DEFAULT_TERM_ENUMERATOR::keep_term(search& state, default_banked_term kept) const {
    std::string key = std::to_string(reinterpret_cast<std::uintptr_t>(kept.value_type));
    for (const std::any& value : kept.values)
        key += "\x1f" + print_value_.print_value(kept.value_type, value);
    if (!state.seen.insert(std::move(key)).second) return;
    ++state.kept;
    state.bank[state.size].push_back(std::move(kept));
}

// Chooses the arguments one at a time, each a kept term of the type the definition takes there, so that their sizes
// add up to `remaining`; then applies the definition on every row and keeps the result.
DEFAULT_TERM_ENUMERATOR_TEMPLATE
void DEFAULT_TERM_ENUMERATOR::combine_arguments(search& state,
                                                const std::shared_ptr<const function_definition>& applied,
                                        size_t remaining, std::vector<const default_banked_term*>& chosen) const {
    if (state.kept >= max_terms_) return;
    const function_signature& applied_signature = std::get<function_signature>(applied->function_type->content);
    const size_t arity = applied_signature.parameter_types.size();
    if (chosen.size() < arity) {
        const size_t later = arity - chosen.size() - 1;
        const type* const wanted_type = applied_signature.parameter_types[chosen.size()];
        for (size_t size = 1; size + later <= remaining; ++size) {
            for (const default_banked_term& argument : state.bank[size]) {
                if (argument.value_type != wanted_type) continue;
                chosen.push_back(&argument);
                combine_arguments(state, applied, remaining - size, chosen);
                chosen.pop_back();
            }
        }
        return;
    }
    if (remaining != 0) return;
    std::vector<std::any> values;
    for (size_t row = 0; row < state.inputs.size(); ++row) {
        std::vector<std::any> arguments;
        for (const default_banked_term* const argument : chosen)
            arguments.push_back(argument->values[row]);
        record scratch{.output = {}, .steps = 0, .evaluations = {}};
        size_t remaining_steps = steps_per_call_;
        try {
            values.push_back(applied->callable(scratch, remaining_steps, arguments.data()));
        } catch (const evaluation_failure&) {
            return;
        }
    }
    std::vector<term> children;
    for (const default_banked_term* const argument : chosen)
        children.push_back(argument->built);
    term built{.content = term::call{.definition = applied, .children = std::move(children)}};
    keep_term(state, default_banked_term{.built = std::move(built),
                                 .value_type = applied_signature.return_type,
                                 .values = std::move(values),
                                 .size = state.size});
}

#undef DEFAULT_TERM_ENUMERATOR_TEMPLATE
#undef DEFAULT_TERM_ENUMERATOR

#endif
