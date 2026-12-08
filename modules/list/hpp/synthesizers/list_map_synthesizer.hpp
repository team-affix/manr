#ifndef LIST_MAP_SYNTHESIZER_HPP
#define LIST_MAP_SYNTHESIZER_HPP

#include <any>
#include <cstddef>
#include <memory>
#include <utility>
#include <vector>
#include "value_objects/example.hpp"
#include "value_objects/function_definition.hpp"
#include "value_objects/function_signature.hpp"
#include "value_objects/integer_list.hpp"
#include "value_objects/term.hpp"
#include "value_objects/type.hpp"

// Proposes map(f, xs) for a list input xs as long as every output list: f is the smallest of the candidates proposed
// for the element pairs, each input element and the output element in its place. The function is its own context:
// its rows are the elements.
template<typename ICollectCandidates, typename IWriteTerm, typename IMakeDefinition>
struct list_map_synthesizer {
    list_map_synthesizer(ICollectCandidates& collect_candidates, IWriteTerm& write_term,
                         IMakeDefinition& make_definition, const type* integer_type, const type* list_type,
                         std::shared_ptr<const function_definition> map);
    std::shared_ptr<const function_definition> synthesize(const function_signature& signature,
                                                          const std::vector<example>& rows) const;
private:
    ICollectCandidates& collect_candidates_;
    IWriteTerm& write_term_;
    IMakeDefinition& make_definition_;
    const type* integer_type_;
    const type* list_type_;
    std::shared_ptr<const function_definition> map_;
};

#define LIST_MAP_SYNTHESIZER_TEMPLATE                                                                               \
    template<typename ICollectCandidates, typename IWriteTerm, typename IMakeDefinition>
#define LIST_MAP_SYNTHESIZER list_map_synthesizer<ICollectCandidates, IWriteTerm, IMakeDefinition>

LIST_MAP_SYNTHESIZER_TEMPLATE
LIST_MAP_SYNTHESIZER::list_map_synthesizer(ICollectCandidates& collect_candidates, IWriteTerm& write_term,
                                           IMakeDefinition& make_definition, const type* integer_type,
                                           const type* list_type, std::shared_ptr<const function_definition> map)
    : collect_candidates_(collect_candidates)
    , write_term_(write_term)
    , make_definition_(make_definition)
    , integer_type_(integer_type)
    , list_type_(list_type)
    , map_(std::move(map)) {}

LIST_MAP_SYNTHESIZER_TEMPLATE
std::shared_ptr<const function_definition> LIST_MAP_SYNTHESIZER::synthesize(const function_signature& signature,
                                                                            const std::vector<example>& rows) const {
    if (signature.return_type != list_type_) return nullptr;
    const function_signature element_signature{.parameter_types = {integer_type_}, .return_type = integer_type_};
    for (size_t column = 0; column < signature.parameter_types.size(); ++column) {
        if (signature.parameter_types[column] != list_type_) continue;
        std::vector<example> elements;
        bool aligned = true;
        for (const example& row : rows) {
            const integer_list& input = std::any_cast<const integer_list&>(row.inputs[column]);
            const integer_list& output = std::any_cast<const integer_list&>(row.output);
            aligned = aligned && input.size() == output.size();
            if (!aligned) break;
            for (size_t index = 0; index < input.size(); ++index)
                elements.push_back(example{.inputs = {std::any(input[index])}, .output = std::any(output[index])});
        }
        if (!aligned || elements.empty()) continue;
        std::shared_ptr<const function_definition> smallest;
        for (std::shared_ptr<const function_definition>& candidate :
             collect_candidates_.collect_candidates(element_signature, elements)) {
            const bool smaller = smallest == nullptr ||
                                 candidate->expression->nodes.size() < smallest->expression->nodes.size();
            if (smaller) smallest = std::move(candidate);
        }
        if (smallest == nullptr) continue;
        const term mapped{.content = term::call{
                              .definition = map_,
                              .children = {term{.content = term::reference{.definition = smallest}},
                                           term{.content = term::param{.index = column}}}}};
        return make_definition_.make_definition("mapped", write_term_.write_term(signature.parameter_types, mapped));
    }
    return nullptr;
}

#undef LIST_MAP_SYNTHESIZER_TEMPLATE
#undef LIST_MAP_SYNTHESIZER

#endif
