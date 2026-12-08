#ifndef LIST_ENUMERATED_SUM_SYNTHESIZER_HPP
#define LIST_ENUMERATED_SUM_SYNTHESIZER_HPP

#include <any>
#include <cstddef>
#include <map>
#include <memory>
#include <optional>
#include <utility>
#include <vector>
#include "value_objects/banked_term.hpp"
#include "value_objects/example.hpp"
#include "value_objects/function_definition.hpp"
#include "value_objects/function_signature.hpp"
#include "value_objects/integer.hpp"
#include "value_objects/integer_list.hpp"
#include "value_objects/term.hpp"
#include "value_objects/type.hpp"

// Proposes fold(add, c, map(g, xs)) for a list input xs and an integer output, with g the smallest enumerated term on
// the elements seen for which every row's output is c plus g of each element, the same c on every row. It needs no
// more rows than elements, so it finds Σ(2x + 1) or Σx² from a few lists, where solving for g's values cannot.
template<typename IEnumerateTerms, typename IMakeLiteral, typename IWriteTerm, typename IMakeDefinition>
struct list_enumerated_sum_synthesizer {
    list_enumerated_sum_synthesizer(IEnumerateTerms& enumerate_terms, IMakeLiteral& make_literal,
                                    IWriteTerm& write_term, IMakeDefinition& make_definition,
                                    const type* integer_type, const type* list_type,
                                    std::shared_ptr<const function_definition> add,
                                    std::shared_ptr<const function_definition> map,
                                    std::shared_ptr<const function_definition> fold);
    std::shared_ptr<const function_definition> synthesize(const function_signature& signature,
                                                          const std::vector<example>& rows) const;
private:
    IEnumerateTerms& enumerate_terms_;
    IMakeLiteral& make_literal_;
    IWriteTerm& write_term_;
    IMakeDefinition& make_definition_;
    const type* integer_type_;
    const type* list_type_;
    std::shared_ptr<const function_definition> add_;
    std::shared_ptr<const function_definition> map_;
    std::shared_ptr<const function_definition> fold_;
};

#define LIST_ENUMERATED_SUM_SYNTHESIZER_TEMPLATE                                                                    \
    template<typename IEnumerateTerms, typename IMakeLiteral, typename IWriteTerm, typename IMakeDefinition>
#define LIST_ENUMERATED_SUM_SYNTHESIZER                                                                             \
    list_enumerated_sum_synthesizer<IEnumerateTerms, IMakeLiteral, IWriteTerm, IMakeDefinition>

LIST_ENUMERATED_SUM_SYNTHESIZER_TEMPLATE
LIST_ENUMERATED_SUM_SYNTHESIZER::list_enumerated_sum_synthesizer(IEnumerateTerms& enumerate_terms,
                                                                 IMakeLiteral& make_literal, IWriteTerm& write_term,
                                                                 IMakeDefinition& make_definition,
                                                                 const type* integer_type, const type* list_type,
                                                                 std::shared_ptr<const function_definition> add,
                                                                 std::shared_ptr<const function_definition> map,
                                                                 std::shared_ptr<const function_definition> fold)
    : enumerate_terms_(enumerate_terms)
    , make_literal_(make_literal)
    , write_term_(write_term)
    , make_definition_(make_definition)
    , integer_type_(integer_type)
    , list_type_(list_type)
    , add_(std::move(add))
    , map_(std::move(map))
    , fold_(std::move(fold)) {}

LIST_ENUMERATED_SUM_SYNTHESIZER_TEMPLATE
std::shared_ptr<const function_definition> LIST_ENUMERATED_SUM_SYNTHESIZER::synthesize(
    const function_signature& signature, const std::vector<example>& rows) const {
    if (signature.return_type != integer_type_ || rows.empty()) return nullptr;
    for (size_t column = 0; column < signature.parameter_types.size(); ++column) {
        if (signature.parameter_types[column] != list_type_) continue;
        std::map<integer, size_t> positions;
        std::vector<std::vector<std::any>> elements;
        for (const example& row : rows) {
            for (const integer& element : std::any_cast<const integer_list&>(row.inputs[column])) {
                if (!positions.emplace(element, elements.size()).second) continue;
                elements.push_back(std::vector<std::any>{std::any(element)});
            }
        }
        if (elements.empty()) continue;
        const std::vector<banked_term>& bank = enumerate_terms_.enumerate_terms({integer_type_}, elements);
        for (const banked_term& kept : bank) {
            if (kept.value_type != integer_type_) continue;
            std::optional<integer> start;
            bool fits = true;
            for (size_t row = 0; row < rows.size() && fits; ++row) {
                integer sum = 0;
                for (const integer& element : std::any_cast<const integer_list&>(rows[row].inputs[column]))
                    sum += std::any_cast<const integer&>(kept.values[positions.at(element)]);
                const integer difference = std::any_cast<const integer&>(rows[row].output) - sum;
                if (!start.has_value()) start = difference;
                fits = start.value() == difference;
            }
            if (!fits) continue;
            const std::shared_ptr<const function_definition> element_function =
                make_definition_.make_definition("element", write_term_.write_term({integer_type_}, kept.built));
            const term mapped{.content = term::call{
                                  .definition = map_,
                                  .children = {term{.content = term::reference{.definition = element_function}},
                                               term{.content = term::param{.index = column}}}}};
            const term summed{.content = term::call{
                                  .definition = fold_,
                                  .children = {term{.content = term::reference{.definition = add_}},
                                               term{.content = term::call{
                                                        .definition = make_literal_.make_literal(
                                                            integer_type_, std::any(start.value())),
                                                        .children = {}}},
                                               mapped}}};
            return make_definition_.make_definition("summed",
                                                    write_term_.write_term(signature.parameter_types, summed));
        }
    }
    return nullptr;
}

#undef LIST_ENUMERATED_SUM_SYNTHESIZER_TEMPLATE
#undef LIST_ENUMERATED_SUM_SYNTHESIZER

#endif
