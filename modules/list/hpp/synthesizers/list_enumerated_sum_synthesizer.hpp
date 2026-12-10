#ifndef LIST_ENUMERATED_SUM_SYNTHESIZER_HPP
#define LIST_ENUMERATED_SUM_SYNTHESIZER_HPP

#include <any>
#include <cstddef>
#include <map>
#include <memory>
#include <optional>
#include <utility>
#include <vector>
#include "value_objects/default_banked_term.hpp"
#include "value_objects/example.hpp"
#include "value_objects/function_definition.hpp"
#include "value_objects/function_signature.hpp"
#include "value_objects/integer.hpp"
#include "value_objects/integer_list.hpp"
#include "value_objects/term.hpp"
#include "value_objects/type.hpp"

// The largest list term a sum is taken over, unless the caller says otherwise.
inline constexpr size_t k_list_default_max_source_size = 5;

// Proposes fold(add, c, xs) or fold(add, c, map(g, xs)) for an integer output, with xs a list term over the inputs
// (an input itself, or reverse(x), tail(x), zip_with(subtract, tail(x), x)…: the smallest first) and g the smallest
// enumerated term on its elements for which every row's output is c plus g of each element, the same c on every row.
// The first list term some g fits is taken. It needs no more rows than elements, so it finds Σ(2x + 1) or Σx² from a
// few lists, and Σ of squared steps as a sum over a list of steps.
template<typename IEnumerateTerms0, typename IEnumerateTerms1, typename IMakeLiteral, typename IWriteTerm,
         typename IMakeDefinition>
struct list_enumerated_sum_synthesizer {
    list_enumerated_sum_synthesizer(IEnumerateTerms0& enumerate_sources, IEnumerateTerms1& enumerate_elements,
                                    IMakeLiteral& make_literal, IWriteTerm& write_term,
                                    IMakeDefinition& make_definition, const type* integer_type,
                                    const type* list_type, std::shared_ptr<const function_definition> add,
                                    std::shared_ptr<const function_definition> map,
                                    std::shared_ptr<const function_definition> fold,
                                    size_t max_source_size = k_list_default_max_source_size);
    std::shared_ptr<const function_definition> synthesize(const function_signature& signature,
                                                          const std::vector<example>& rows) const;
private:
    std::optional<integer> find_start(const std::vector<example>& rows, const default_banked_term& source,
                                      const std::map<integer, size_t>& positions,
                                      const std::vector<std::any>* element_values) const;

    IEnumerateTerms0& enumerate_sources_;
    IEnumerateTerms1& enumerate_elements_;
    IMakeLiteral& make_literal_;
    IWriteTerm& write_term_;
    IMakeDefinition& make_definition_;
    const type* integer_type_;
    const type* list_type_;
    std::shared_ptr<const function_definition> add_;
    std::shared_ptr<const function_definition> map_;
    std::shared_ptr<const function_definition> fold_;
    size_t max_source_size_;
};

#define LIST_ENUMERATED_SUM_SYNTHESIZER_TEMPLATE                                                                       \
    template<typename IEnumerateTerms0, typename IEnumerateTerms1, typename IMakeLiteral, typename IWriteTerm,         \
             typename IMakeDefinition>
#define LIST_ENUMERATED_SUM_SYNTHESIZER                                                                                \
    list_enumerated_sum_synthesizer<IEnumerateTerms0, IEnumerateTerms1, IMakeLiteral, IWriteTerm, IMakeDefinition>

LIST_ENUMERATED_SUM_SYNTHESIZER_TEMPLATE
LIST_ENUMERATED_SUM_SYNTHESIZER::list_enumerated_sum_synthesizer(
    IEnumerateTerms0& enumerate_sources, IEnumerateTerms1& enumerate_elements, IMakeLiteral& make_literal,
    IWriteTerm& write_term, IMakeDefinition& make_definition, const type* integer_type, const type* list_type,
    std::shared_ptr<const function_definition> add, std::shared_ptr<const function_definition> map,
    std::shared_ptr<const function_definition> fold, size_t max_source_size)
    : enumerate_sources_(enumerate_sources)
    , enumerate_elements_(enumerate_elements)
    , make_literal_(make_literal)
    , write_term_(write_term)
    , make_definition_(make_definition)
    , integer_type_(integer_type)
    , list_type_(list_type)
    , add_(std::move(add))
    , map_(std::move(map))
    , fold_(std::move(fold))
    , max_source_size_(max_source_size) {}

LIST_ENUMERATED_SUM_SYNTHESIZER_TEMPLATE
std::shared_ptr<const function_definition> LIST_ENUMERATED_SUM_SYNTHESIZER::synthesize(
    const function_signature& signature, const std::vector<example>& rows) const {
    if (signature.return_type != integer_type_ || rows.empty()) return nullptr;
    std::vector<std::vector<std::any>> inputs;
    for (const example& row : rows)
        inputs.push_back(row.inputs);
    const std::shared_ptr<const std::vector<default_banked_term>> source_bank =
        enumerate_sources_.enumerate_terms(signature.parameter_types, inputs);
    for (const default_banked_term& source : *source_bank) {
        if (source.value_type != list_type_ || source.size > max_source_size_) continue;
        std::map<integer, size_t> positions;
        std::vector<std::vector<std::any>> elements;
        for (const std::any& value : source.values) {
            for (const integer& element : std::any_cast<const integer_list&>(value)) {
                if (!positions.emplace(element, elements.size()).second) continue;
                elements.push_back(std::vector<std::any>{std::any(element)});
            }
        }
        if (elements.empty()) continue;
        std::optional<term> mapped;
        std::optional<integer> start = find_start(rows, source, positions, nullptr);
        if (start.has_value()) mapped = source.built;
        const std::shared_ptr<const std::vector<default_banked_term>> kept_bank =
            enumerate_elements_.enumerate_terms({integer_type_}, elements);
        for (const default_banked_term& kept : *kept_bank) {
            if (mapped.has_value()) break;
            if (kept.value_type != integer_type_) continue;
            start = find_start(rows, source, positions, &kept.values);
            if (!start.has_value()) continue;
            const std::shared_ptr<const function_definition> element_function =
                make_definition_.make_definition("element", write_term_.write_term({integer_type_}, kept.built));
            mapped = term{.content = term::call{
                              .definition = map_,
                              .children = {term{.content = term::reference{.definition = element_function}},
                                           source.built}}};
        }
        if (!mapped.has_value()) continue;
        const term summed{.content = term::call{
                              .definition = fold_,
                              .children = {term{.content = term::reference{.definition = add_}},
                                           term{.content = term::call{
                                                    .definition = make_literal_.make_literal(
                                                        integer_type_, std::any(start.value())),
                                                    .children = {}}},
                                           mapped.value()}}};
        return make_definition_.make_definition("summed", write_term_.write_term(signature.parameter_types, summed));
    }
    return nullptr;
}

// The c for which every row's output is c plus the sum over the source's list on that row, each element through the
// element values (the element itself when there are none); nothing when the rows disagree.
LIST_ENUMERATED_SUM_SYNTHESIZER_TEMPLATE
std::optional<integer> LIST_ENUMERATED_SUM_SYNTHESIZER::find_start(const std::vector<example>& rows,
                                                                   const default_banked_term& source,
                                                                   const std::map<integer, size_t>& positions,
                                                                   const std::vector<std::any>* element_values) const {
    std::optional<integer> start;
    for (size_t row = 0; row < rows.size(); ++row) {
        integer sum = 0;
        for (const integer& element : std::any_cast<const integer_list&>(source.values[row]))
            sum += element_values == nullptr ? element
                                             : std::any_cast<const integer&>((*element_values)[positions.at(element)]);
        const integer difference = std::any_cast<const integer&>(rows[row].output) - sum;
        if (start.has_value() && start.value() != difference) return std::nullopt;
        start = difference;
    }
    return start;
}

#undef LIST_ENUMERATED_SUM_SYNTHESIZER_TEMPLATE
#undef LIST_ENUMERATED_SUM_SYNTHESIZER

#endif
