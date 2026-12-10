#ifndef DEFAULT_DECOMPOSING_SYNTHESIZER_HPP
#define DEFAULT_DECOMPOSING_SYNTHESIZER_HPP

#include <any>
#include <cstddef>
#include <map>
#include <optional>
#include <memory>
#include <set>
#include <string>
#include <utility>
#include <variant>
#include <vector>
#include "value_objects/default_banked_term.hpp"
#include "value_objects/evaluation.hpp"
#include "value_objects/evaluation_failure.hpp"
#include "value_objects/example.hpp"
#include "value_objects/expression.hpp"
#include "value_objects/function_definition.hpp"
#include "value_objects/function_signature.hpp"
#include "value_objects/term.hpp"
#include "value_objects/type.hpp"

// The largest intermediate term a data set is decomposed through, the most tried, the most of those tried with two
// functions chained, the largest function applied first when two are chained, and the steps one application may
// take, unless the caller says otherwise.
inline constexpr size_t k_default_default_max_intermediate_size = 5;
inline constexpr size_t k_default_default_max_intermediates = 1000;
inline constexpr size_t k_default_default_max_chained_intermediates = 20;
inline constexpr size_t k_default_default_max_chained_size = 4;
inline constexpr size_t k_default_default_steps_per_application = 1000;

// Proposes h(g(x)): the data set decomposed through an intermediate value. g is a small enumerated term over the
// inputs whose value decides every row's output (rows on which it agrees give one output), so the outputs are a
// function of it; h is fitted on rows from g's values to the outputs. It is the one rule read across a cut drawn at
// g: the cut above g sees only g's values, and whatever agrees with the outputs there replaces it. h is a candidate the
// collector proposes on those rows (constants), or one of the given functions, small definitions of one parameter, or
// two of them chained, h2(h1(g)), when h1's values still decide the outputs. The smallest h(g) is proposed.
template<typename IEnumerateTerms, typename ICollectCandidates, typename ICompareValues, typename IPrintValue,
         typename IWriteTerm, typename IMakeDefinition>
struct default_decomposing_synthesizer {
    default_decomposing_synthesizer(IEnumerateTerms& enumerate_terms, ICollectCandidates& collect_candidates,
                            ICompareValues& compare_values, IPrintValue& print_value, IWriteTerm& write_term,
                            IMakeDefinition& make_definition,
                            std::vector<std::shared_ptr<const function_definition>> functions,
                            size_t max_intermediate_size = k_default_default_max_intermediate_size,
                            size_t max_intermediates = k_default_default_max_intermediates,
                            size_t max_chained_intermediates = k_default_default_max_chained_intermediates,
                            size_t max_chained_size = k_default_default_max_chained_size);
    std::shared_ptr<const function_definition> synthesize(const function_signature& signature,
                                                          const std::vector<example>& rows) const;
private:
    using definition_t = std::shared_ptr<const function_definition>;
    struct fit {
        term built;
        size_t size;
    };

    std::optional<std::vector<example>> derive_rows(const function_signature& signature,
                                                    const std::vector<example>& rows, const type* value_type,
                                                    const std::vector<std::any>& values) const;
    std::optional<std::vector<std::any>> apply_function(const definition_t& applied,
                                                        const std::vector<example>& rows) const;
    void find_outer(const function_signature& signature, const std::vector<example>& derived, const term& inner,
                    const type* inner_type, size_t inner_size, std::optional<fit>& smallest) const;
    static const function_signature& signature_of(const definition_t& definition);
    static size_t size_of(const definition_t& definition);

    IEnumerateTerms& enumerate_terms_;
    ICollectCandidates& collect_candidates_;
    ICompareValues& compare_values_;
    IPrintValue& print_value_;
    IWriteTerm& write_term_;
    IMakeDefinition& make_definition_;
    std::vector<definition_t> functions_;
    size_t max_intermediate_size_;
    size_t max_intermediates_;
    size_t max_chained_intermediates_;
    size_t max_chained_size_;
};

#define DEFAULT_DECOMPOSING_SYNTHESIZER_TEMPLATE                                                                       \
    template<typename IEnumerateTerms, typename ICollectCandidates, typename ICompareValues, typename IPrintValue,     \
             typename IWriteTerm, typename IMakeDefinition>
#define DEFAULT_DECOMPOSING_SYNTHESIZER                                                                                \
    default_decomposing_synthesizer<IEnumerateTerms, ICollectCandidates, ICompareValues, IPrintValue, IWriteTerm,      \
                            IMakeDefinition>

DEFAULT_DECOMPOSING_SYNTHESIZER_TEMPLATE
DEFAULT_DECOMPOSING_SYNTHESIZER::default_decomposing_synthesizer(IEnumerateTerms& enumerate_terms,
                                                 ICollectCandidates& collect_candidates,
                                                 ICompareValues& compare_values, IPrintValue& print_value,
                                                 IWriteTerm& write_term, IMakeDefinition& make_definition,
                                                 std::vector<definition_t> functions, size_t max_intermediate_size,
                                                 size_t max_intermediates, size_t max_chained_intermediates,
                                                 size_t max_chained_size)
    : enumerate_terms_(enumerate_terms)
    , collect_candidates_(collect_candidates)
    , compare_values_(compare_values)
    , print_value_(print_value)
    , write_term_(write_term)
    , make_definition_(make_definition)
    , functions_(std::move(functions))
    , max_intermediate_size_(max_intermediate_size)
    , max_intermediates_(max_intermediates)
    , max_chained_intermediates_(max_chained_intermediates)
    , max_chained_size_(max_chained_size) {}

DEFAULT_DECOMPOSING_SYNTHESIZER_TEMPLATE
std::shared_ptr<const function_definition> DEFAULT_DECOMPOSING_SYNTHESIZER::synthesize(
    const function_signature& signature, const std::vector<example>& rows) const {
    if (rows.empty()) return nullptr;
    std::vector<std::vector<std::any>> inputs;
    std::set<std::string> outputs_seen;
    for (const example& row : rows) {
        inputs.push_back(row.inputs);
        outputs_seen.insert(print_value_.print_value(signature.return_type, row.output));
    }
    if (outputs_seen.size() < 2) return nullptr;
    std::optional<fit> smallest;
    size_t tried = 0;
    const std::shared_ptr<const std::vector<default_banked_term>> intermediate_bank =
        enumerate_terms_.enumerate_terms(signature.parameter_types, inputs);
    for (const default_banked_term& intermediate : *intermediate_bank) {
        if (tried >= max_intermediates_ || intermediate.size > max_intermediate_size_) break;
        if (intermediate.size < 2 || std::holds_alternative<function_signature>(intermediate.value_type->content))
            continue;
        const std::optional<std::vector<example>> derived =
            derive_rows(signature, rows, intermediate.value_type, intermediate.values);
        if (!derived.has_value()) continue;
        ++tried;
        const function_signature through{.parameter_types = {intermediate.value_type},
                                         .return_type = signature.return_type};
        for (const definition_t& outer : collect_candidates_.collect_candidates(through, derived.value())) {
            const size_t size = intermediate.size + 1 + size_of(outer);
            if (smallest.has_value() && size >= smallest.value().size) continue;
            smallest = fit{.built = term{.content = term::call{.definition = outer, .children = {intermediate.built}}},
                           .size = size};
        }
        find_outer(signature, derived.value(), intermediate.built, intermediate.value_type, intermediate.size,
                   smallest);
        std::set<std::string> chained_seen;
        for (const definition_t& first : functions_) {
            if (tried > max_chained_intermediates_) break;
            const function_signature& first_signature = signature_of(first);
            if (first_signature.parameter_types.front() != intermediate.value_type ||
                size_of(first) > max_chained_size_)
                continue;
            const std::optional<std::vector<std::any>> values = apply_function(first, derived.value());
            if (!values.has_value()) continue;
            std::string key;
            for (const std::any& value : values.value())
                key += print_value_.print_value(first_signature.return_type, value) + "\x1f";
            if (!chained_seen.insert(key).second) continue;
            const std::optional<std::vector<example>> chained =
                derive_rows(signature, derived.value(), first_signature.return_type, values.value());
            if (!chained.has_value()) continue;
            const term inner{.content = term::call{.definition = first, .children = {intermediate.built}}};
            find_outer(signature, chained.value(), inner, first_signature.return_type,
                       intermediate.size + 1 + size_of(first), smallest);
        }
    }
    if (!smallest.has_value()) return nullptr;
    return make_definition_.make_definition("composed",
                                            write_term_.write_term(signature.parameter_types, smallest.value().built));
}

// Rows from each distinct value to the output the rows giving it give, when they all give one; nothing when two rows
// with one value give two outputs.
DEFAULT_DECOMPOSING_SYNTHESIZER_TEMPLATE
std::optional<std::vector<example>> DEFAULT_DECOMPOSING_SYNTHESIZER::derive_rows(const function_signature& signature,
                                                                         const std::vector<example>& rows,
                                                                         const type* value_type,
                                                                         const std::vector<std::any>& values) const {
    std::map<std::string, size_t> positions;
    std::vector<example> derived;
    for (size_t row = 0; row < rows.size(); ++row) {
        const auto [found, inserted] = positions.emplace(print_value_.print_value(value_type, values[row]),
                                                         derived.size());
        if (inserted) {
            derived.push_back(example{.inputs = {values[row]}, .output = rows[row].output});
            continue;
        }
        if (!compare_values_.compare_values(signature.return_type, derived[found->second].output, rows[row].output))
            return std::nullopt;
    }
    return derived;
}

// The function's value on each row's one input; nothing when it fails on one.
DEFAULT_DECOMPOSING_SYNTHESIZER_TEMPLATE
std::optional<std::vector<std::any>> DEFAULT_DECOMPOSING_SYNTHESIZER::apply_function(const definition_t& applied,
                                                                             const std::vector<example>& rows) const {
    std::vector<std::any> values;
    for (const example& row : rows) {
        record scratch{.output = {}, .steps = 0, .evaluations = {}};
        size_t remaining_steps = k_default_default_steps_per_application;
        try {
            values.push_back(applied->callable(scratch, remaining_steps, row.inputs.data()));
        } catch (const evaluation_failure&) {
            return std::nullopt;
        }
    }
    return values;
}

// Keeps the smallest given function that gives every row's output from its input, applied to `inner`.
DEFAULT_DECOMPOSING_SYNTHESIZER_TEMPLATE
void DEFAULT_DECOMPOSING_SYNTHESIZER::find_outer(const function_signature& signature,
                                                 const std::vector<example>& derived,
                                         const term& inner, const type* inner_type, size_t inner_size,
                                         std::optional<fit>& smallest) const {
    for (const definition_t& outer : functions_) {
        const function_signature& outer_signature = signature_of(outer);
        if (outer_signature.parameter_types.front() != inner_type ||
            outer_signature.return_type != signature.return_type)
            continue;
        const size_t size = inner_size + 1 + size_of(outer);
        if (smallest.has_value() && size >= smallest.value().size) continue;
        const std::optional<std::vector<std::any>> values = apply_function(outer, derived);
        if (!values.has_value()) continue;
        bool gives_outputs = true;
        for (size_t row = 0; row < derived.size() && gives_outputs; ++row)
            gives_outputs = compare_values_.compare_values(signature.return_type, values.value()[row],
                                                           derived[row].output);
        if (!gives_outputs) continue;
        smallest = fit{.built = term{.content = term::call{.definition = outer, .children = {inner}}}, .size = size};
    }
}

DEFAULT_DECOMPOSING_SYNTHESIZER_TEMPLATE
const function_signature& DEFAULT_DECOMPOSING_SYNTHESIZER::signature_of(const definition_t& definition) {
    return std::get<function_signature>(definition->function_type->content);
}

DEFAULT_DECOMPOSING_SYNTHESIZER_TEMPLATE
size_t DEFAULT_DECOMPOSING_SYNTHESIZER::size_of(const definition_t& definition) {
    return definition->expression == nullptr ? 1 : definition->expression->nodes.size();
}

#undef DEFAULT_DECOMPOSING_SYNTHESIZER_TEMPLATE
#undef DEFAULT_DECOMPOSING_SYNTHESIZER

#endif
