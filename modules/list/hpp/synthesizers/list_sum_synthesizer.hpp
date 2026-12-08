#ifndef LIST_SUM_SYNTHESIZER_HPP
#define LIST_SUM_SYNTHESIZER_HPP

#include <any>
#include <cstddef>
#include <map>
#include <memory>
#include <optional>
#include <utility>
#include <vector>
#include "value_objects/example.hpp"
#include "value_objects/function_definition.hpp"
#include "value_objects/function_signature.hpp"
#include "value_objects/integer.hpp"
#include "value_objects/integer_list.hpp"
#include "value_objects/term.hpp"
#include "value_objects/type.hpp"

// Proposes fold(add, c, map(g, xs)) for a list input xs and an integer output: a sum over the elements, each through
// g. Every output is c plus g of each element, so the values g takes on the elements seen, and c, are the unknowns of
// a linear system, one equation per row, solved exactly. g is then the smallest of the candidates proposed for those
// values: its rows are the distinct elements. A sum of positive squares or a count of large elements is found this
// way, where the fold's step, a conditional, is too large to enumerate.
template<typename ISolveLinear, typename ICollectCandidates, typename IMakeLiteral, typename IWriteTerm,
         typename IMakeDefinition>
struct list_sum_synthesizer {
    list_sum_synthesizer(ISolveLinear& solve_linear, ICollectCandidates& collect_candidates,
                         IMakeLiteral& make_literal, IWriteTerm& write_term, IMakeDefinition& make_definition,
                         const type* integer_type, const type* list_type,
                         std::shared_ptr<const function_definition> add,
                         std::shared_ptr<const function_definition> map,
                         std::shared_ptr<const function_definition> fold);
    std::shared_ptr<const function_definition> synthesize(const function_signature& signature,
                                                          const std::vector<example>& rows) const;
private:
    ISolveLinear& solve_linear_;
    ICollectCandidates& collect_candidates_;
    IMakeLiteral& make_literal_;
    IWriteTerm& write_term_;
    IMakeDefinition& make_definition_;
    const type* integer_type_;
    const type* list_type_;
    std::shared_ptr<const function_definition> add_;
    std::shared_ptr<const function_definition> map_;
    std::shared_ptr<const function_definition> fold_;
};

#define LIST_SUM_SYNTHESIZER_TEMPLATE                                                                               \
    template<typename ISolveLinear, typename ICollectCandidates, typename IMakeLiteral, typename IWriteTerm,        \
             typename IMakeDefinition>
#define LIST_SUM_SYNTHESIZER                                                                                        \
    list_sum_synthesizer<ISolveLinear, ICollectCandidates, IMakeLiteral, IWriteTerm, IMakeDefinition>

LIST_SUM_SYNTHESIZER_TEMPLATE
LIST_SUM_SYNTHESIZER::list_sum_synthesizer(ISolveLinear& solve_linear, ICollectCandidates& collect_candidates,
                                           IMakeLiteral& make_literal, IWriteTerm& write_term,
                                           IMakeDefinition& make_definition, const type* integer_type,
                                           const type* list_type, std::shared_ptr<const function_definition> add,
                                           std::shared_ptr<const function_definition> map,
                                           std::shared_ptr<const function_definition> fold)
    : solve_linear_(solve_linear)
    , collect_candidates_(collect_candidates)
    , make_literal_(make_literal)
    , write_term_(write_term)
    , make_definition_(make_definition)
    , integer_type_(integer_type)
    , list_type_(list_type)
    , add_(std::move(add))
    , map_(std::move(map))
    , fold_(std::move(fold)) {}

LIST_SUM_SYNTHESIZER_TEMPLATE
std::shared_ptr<const function_definition> LIST_SUM_SYNTHESIZER::synthesize(const function_signature& signature,
                                                                            const std::vector<example>& rows) const {
    using rational = typename ISolveLinear::rational;
    if (signature.return_type != integer_type_) return nullptr;
    const function_signature element_signature{.parameter_types = {integer_type_}, .return_type = integer_type_};
    for (size_t column = 0; column < signature.parameter_types.size(); ++column) {
        if (signature.parameter_types[column] != list_type_) continue;
        std::map<integer, size_t> unknowns;
        for (const example& row : rows)
            for (const integer& element : std::any_cast<const integer_list&>(row.inputs[column]))
                unknowns.emplace(element, unknowns.size() + 1);
        if (unknowns.empty() || rows.size() < unknowns.size() + 2) continue;
        std::vector<std::vector<rational>> equations;
        for (const example& row : rows) {
            std::vector<rational> equation(unknowns.size() + 2, rational(0));
            equation.front() = rational(1);
            for (const integer& element : std::any_cast<const integer_list&>(row.inputs[column]))
                equation[unknowns.at(element)] += rational(1);
            equation.back() = rational(std::any_cast<const integer&>(row.output));
            equations.push_back(std::move(equation));
        }
        const std::optional<std::vector<rational>> solution = solve_linear_.solve_linear(std::move(equations));
        if (!solution.has_value()) continue;
        bool integral = true;
        for (const rational& value : solution.value())
            integral = integral && denominator(value) == 1;
        if (!integral) continue;
        std::vector<example> elements;
        for (const auto& [element, index] : unknowns)
            elements.push_back(example{.inputs = {std::any(element)},
                                       .output = std::any(integer(numerator(solution.value()[index])))});
        std::shared_ptr<const function_definition> smallest;
        for (std::shared_ptr<const function_definition>& candidate :
             collect_candidates_.collect_candidates(element_signature, elements)) {
            const bool smaller = smallest == nullptr ||
                                 candidate->expression->nodes.size() < smallest->expression->nodes.size();
            if (smaller) smallest = std::move(candidate);
        }
        if (smallest == nullptr) continue;
        const integer start = numerator(solution.value().front());
        const term mapped{.content = term::call{
                              .definition = map_,
                              .children = {term{.content = term::reference{.definition = smallest}},
                                           term{.content = term::param{.index = column}}}}};
        const term summed{.content = term::call{
                              .definition = fold_,
                              .children = {term{.content = term::reference{.definition = add_}},
                                           term{.content = term::call{
                                                    .definition = make_literal_.make_literal(integer_type_,
                                                                                             std::any(start)),
                                                    .children = {}}},
                                           mapped}}};
        return make_definition_.make_definition("summed", write_term_.write_term(signature.parameter_types, summed));
    }
    return nullptr;
}

#undef LIST_SUM_SYNTHESIZER_TEMPLATE
#undef LIST_SUM_SYNTHESIZER

#endif
