#ifndef ENUMERATING_SYNTHESIZER_HPP
#define ENUMERATING_SYNTHESIZER_HPP

#include <any>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <optional>
#include <string>
#include <typeindex>
#include <unordered_set>
#include <utility>
#include <variant>
#include <vector>
#include "value_objects/evaluation.hpp"
#include "value_objects/evaluation_failure.hpp"
#include "value_objects/example.hpp"
#include "value_objects/function_definition.hpp"
#include "value_objects/function_signature.hpp"
#include "value_objects/term.hpp"
#include "value_objects/type.hpp"

// The largest term enumerated, the most terms kept, and the steps one call may take, unless the caller says
// otherwise.
inline constexpr size_t k_core_default_max_term_size = 7;
inline constexpr size_t k_core_default_max_terms = 4000;
inline constexpr size_t k_core_default_steps_per_call = 1000;

// Proposes the smallest term over a vocabulary that gives every row's output, found bottom up: every term of size 1
// (the arguments and the vocabulary's nullary definitions), then of size 2, and so on, built from smaller ones. Two
// terms that give the same values on every row are one term: only the first, the smallest, is kept. Only first-order
// definitions over base types take part.
template<typename IPrintValue, typename IWriteTerm, typename IMakeDefinition>
struct enumerating_synthesizer {
    enumerating_synthesizer(IPrintValue& print_value, IWriteTerm& write_term, IMakeDefinition& make_definition,
                            std::vector<std::shared_ptr<const function_definition>> vocabulary,
                            size_t max_term_size = k_core_default_max_term_size,
                            size_t max_terms = k_core_default_max_terms,
                            size_t steps_per_call = k_core_default_steps_per_call);
    std::shared_ptr<const function_definition> synthesize(const function_signature& signature,
                                                          const std::vector<example>& rows) const;
private:
    struct entry {
        term built;
        const type* value_type;
        std::vector<std::any> values;
    };
    struct search {
        const function_signature& signature;
        const std::vector<example>& rows;
        std::string wanted;
        std::vector<std::vector<entry>> bank;
        std::unordered_set<std::string> seen;
        size_t size;
        size_t kept;
        std::optional<term> found;
    };

    void keep_entry(search& state, entry kept) const;
    void combine_arguments(search& state, const std::shared_ptr<const function_definition>& applied,
                           size_t remaining, std::vector<const entry*>& chosen) const;
    std::string print_values(const type* value_type, const std::vector<std::any>& values) const;

    IPrintValue& print_value_;
    IWriteTerm& write_term_;
    IMakeDefinition& make_definition_;
    std::vector<std::shared_ptr<const function_definition>> vocabulary_;
    size_t max_term_size_;
    size_t max_terms_;
    size_t steps_per_call_;
};

#define ENUMERATING_SYNTHESIZER_TEMPLATE template<typename IPrintValue, typename IWriteTerm, typename IMakeDefinition>
#define ENUMERATING_SYNTHESIZER enumerating_synthesizer<IPrintValue, IWriteTerm, IMakeDefinition>

ENUMERATING_SYNTHESIZER_TEMPLATE
ENUMERATING_SYNTHESIZER::enumerating_synthesizer(IPrintValue& print_value, IWriteTerm& write_term,
                                                 IMakeDefinition& make_definition,
                                                 std::vector<std::shared_ptr<const function_definition>> vocabulary,
                                                 size_t max_term_size, size_t max_terms, size_t steps_per_call)
    : print_value_(print_value)
    , write_term_(write_term)
    , make_definition_(make_definition)
    , vocabulary_(std::move(vocabulary))
    , max_term_size_(max_term_size)
    , max_terms_(max_terms)
    , steps_per_call_(steps_per_call) {}

ENUMERATING_SYNTHESIZER_TEMPLATE
std::shared_ptr<const function_definition> ENUMERATING_SYNTHESIZER::synthesize(
    const function_signature& signature, const std::vector<example>& rows) const {
    const bool comparable = std::holds_alternative<std::type_index>(signature.return_type->content);
    if (rows.empty() || !comparable) return nullptr;
    std::vector<std::any> outputs;
    for (const example& row : rows)
        outputs.push_back(row.output);
    search state{.signature = signature,
                 .rows = rows,
                 .wanted = print_values(signature.return_type, outputs),
                 .bank = std::vector<std::vector<entry>>(max_term_size_ + 1),
                 .seen = {},
                 .size = 1,
                 .kept = 0,
                 .found = std::nullopt};
    for (size_t index = 0; index < signature.parameter_types.size(); ++index) {
        const type* const parameter_type = signature.parameter_types[index];
        if (!std::holds_alternative<std::type_index>(parameter_type->content)) continue;
        std::vector<std::any> values;
        for (const example& row : rows)
            values.push_back(row.inputs[index]);
        keep_entry(state, entry{.built = term{.content = term::param{.index = index}},
                                .value_type = parameter_type,
                                .values = std::move(values)});
    }
    for (; state.size <= max_term_size_; ++state.size) {
        for (const std::shared_ptr<const function_definition>& applied : vocabulary_) {
            std::vector<const entry*> chosen;
            combine_arguments(state, applied, state.size - 1, chosen);
        }
        if (state.found.has_value() || state.kept >= max_terms_) break;
    }
    if (!state.found.has_value()) return nullptr;
    return make_definition_.make_definition("enumerated",
                                            write_term_.write_term(signature.parameter_types, state.found.value()));
}

// Keeps a term unless a smaller one already gives the same values, and notes the first that gives the outputs.
ENUMERATING_SYNTHESIZER_TEMPLATE
void ENUMERATING_SYNTHESIZER::keep_entry(search& state, entry kept) const {
    const std::string printed = print_values(kept.value_type, kept.values);
    const std::string key = std::to_string(reinterpret_cast<std::uintptr_t>(kept.value_type)) + ":" + printed;
    if (!state.seen.insert(key).second) return;
    ++state.kept;
    const bool gives_outputs = kept.value_type == state.signature.return_type && printed == state.wanted;
    if (gives_outputs && !state.found.has_value()) state.found = kept.built;
    state.bank[state.size].push_back(std::move(kept));
}

// Chooses the arguments one at a time, each a kept term of the type the definition takes there, so that their sizes
// add up to `remaining`; then applies the definition on every row and keeps the result.
ENUMERATING_SYNTHESIZER_TEMPLATE
void ENUMERATING_SYNTHESIZER::combine_arguments(search& state,
                                                const std::shared_ptr<const function_definition>& applied,
                                                size_t remaining, std::vector<const entry*>& chosen) const {
    if (state.found.has_value() || state.kept >= max_terms_) return;
    const function_signature& applied_signature = std::get<function_signature>(applied->function_type->content);
    const size_t arity = applied_signature.parameter_types.size();
    if (chosen.size() < arity) {
        const size_t later = arity - chosen.size() - 1;
        const type* const wanted_type = applied_signature.parameter_types[chosen.size()];
        for (size_t size = 1; size + later <= remaining; ++size) {
            for (const entry& argument : state.bank[size]) {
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
    for (size_t row = 0; row < state.rows.size(); ++row) {
        std::vector<std::any> arguments;
        for (const entry* const argument : chosen)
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
    for (const entry* const argument : chosen)
        children.push_back(argument->built);
    term built{.content = term::call{.definition = applied, .children = std::move(children)}};
    keep_entry(state, entry{.built = std::move(built),
                            .value_type = applied_signature.return_type,
                            .values = std::move(values)});
}

ENUMERATING_SYNTHESIZER_TEMPLATE
std::string ENUMERATING_SYNTHESIZER::print_values(const type* value_type, const std::vector<std::any>& values) const {
    std::string printed;
    for (const std::any& value : values)
        printed += print_value_.print_value(value_type, value) + "\x1f";
    return printed;
}

#undef ENUMERATING_SYNTHESIZER_TEMPLATE
#undef ENUMERATING_SYNTHESIZER

#endif
