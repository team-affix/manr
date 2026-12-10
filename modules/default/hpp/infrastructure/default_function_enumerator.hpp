#ifndef DEFAULT_FUNCTION_ENUMERATOR_HPP
#define DEFAULT_FUNCTION_ENUMERATOR_HPP

#include <any>
#include <cstddef>
#include <map>
#include <memory>
#include <typeindex>
#include <utility>
#include <variant>
#include <vector>
#include "value_objects/default_banked_term.hpp"
#include "value_objects/function_definition.hpp"
#include "value_objects/function_signature.hpp"
#include "value_objects/term.hpp"
#include "value_objects/type.hpp"

// The most functions made for each function type, unless the caller says otherwise.
inline constexpr size_t k_default_default_max_functions = 400;

// Enumerates the functions a model may pass as values: the referenced definitions, then for each function type its
// functions, smallest first, as definitions: the terms over its parameters,
// enumerated on probe rows (every combination of the probe values of each parameter's type), that give its return
// type. Two functions that agree on every probe row are one. A term that only calls a referenced definition on the
// parameters in order is that definition, already a term of its own, and is left out. These are the functions a
// higher-order primitive (map, fold, zip_with, filter) is enumerated with.
template<typename IEnumerateTerms, typename IWriteTerm, typename IMakeDefinition>
struct default_function_enumerator {
    default_function_enumerator(IEnumerateTerms& enumerate_terms, IWriteTerm& write_term,
                                IMakeDefinition& make_definition,
                        std::map<const type*, std::vector<std::any>> probes,
                        std::vector<std::shared_ptr<const function_definition>> referenced,
                        size_t max_functions = k_default_default_max_functions);
    std::vector<std::shared_ptr<const function_definition>> enumerate_functions(
        const std::vector<const type*>& function_types) const;
private:
    void enumerate_typed(const type* function_type,
                         std::vector<std::shared_ptr<const function_definition>>& functions) const;
    bool calls_referenced(const term& built) const;

    IEnumerateTerms& enumerate_terms_;
    IWriteTerm& write_term_;
    IMakeDefinition& make_definition_;
    std::map<const type*, std::vector<std::any>> probes_;
    std::vector<std::shared_ptr<const function_definition>> referenced_;
    size_t max_functions_;
};

#define DEFAULT_FUNCTION_ENUMERATOR_TEMPLATE                                                                           \
    template<typename IEnumerateTerms, typename IWriteTerm, typename IMakeDefinition>
#define DEFAULT_FUNCTION_ENUMERATOR default_function_enumerator<IEnumerateTerms, IWriteTerm, IMakeDefinition>

DEFAULT_FUNCTION_ENUMERATOR_TEMPLATE
DEFAULT_FUNCTION_ENUMERATOR::default_function_enumerator(IEnumerateTerms& enumerate_terms, IWriteTerm& write_term,
                                         IMakeDefinition& make_definition,
                                         std::map<const type*, std::vector<std::any>> probes,
                                         std::vector<std::shared_ptr<const function_definition>> referenced,
                                         size_t max_functions)
    : enumerate_terms_(enumerate_terms)
    , write_term_(write_term)
    , make_definition_(make_definition)
    , probes_(std::move(probes))
    , referenced_(std::move(referenced))
    , max_functions_(max_functions) {}

DEFAULT_FUNCTION_ENUMERATOR_TEMPLATE
std::vector<std::shared_ptr<const function_definition>> DEFAULT_FUNCTION_ENUMERATOR::enumerate_functions(
    const std::vector<const type*>& function_types) const {
    std::vector<std::shared_ptr<const function_definition>> functions = referenced_;
    for (const type* const function_type : function_types)
        enumerate_typed(function_type, functions);
    return functions;
}

// Adds the functions of one function type.
DEFAULT_FUNCTION_ENUMERATOR_TEMPLATE
void DEFAULT_FUNCTION_ENUMERATOR::enumerate_typed(const type* function_type,
                                          std::vector<std::shared_ptr<const function_definition>>& functions) const {
    const function_signature& signature = std::get<function_signature>(function_type->content);
    std::vector<std::vector<std::any>> rows{{}};
    for (const type* const parameter_type : signature.parameter_types) {
        const auto found = probes_.find(parameter_type);
        if (found == probes_.end()) return;
        std::vector<std::vector<std::any>> extended;
        for (const std::vector<std::any>& row : rows) {
            for (const std::any& value : found->second) {
                std::vector<std::any> longer = row;
                longer.push_back(value);
                extended.push_back(std::move(longer));
            }
        }
        rows = std::move(extended);
    }
    size_t made = 0;
    const std::shared_ptr<const std::vector<default_banked_term>> kept_bank =
        enumerate_terms_.enumerate_terms(signature.parameter_types, rows);
    for (const default_banked_term& kept : *kept_bank) {
        if (made >= max_functions_) break;
        if (kept.value_type != signature.return_type || calls_referenced(kept.built)) continue;
        functions.push_back(
            make_definition_.make_definition("fn", write_term_.write_term(signature.parameter_types, kept.built)));
        ++made;
    }
}

// Whether the term is a referenced definition called on the parameters in order.
DEFAULT_FUNCTION_ENUMERATOR_TEMPLATE
bool DEFAULT_FUNCTION_ENUMERATOR::calls_referenced(const term& built) const {
    const term::call* const call = std::get_if<term::call>(&built.content);
    if (call == nullptr) return false;
    bool referenced = false;
    for (const std::shared_ptr<const function_definition>& definition : referenced_)
        referenced = referenced || definition == call->definition;
    if (!referenced) return false;
    for (size_t index = 0; index < call->children.size(); ++index) {
        const term::param* const param = std::get_if<term::param>(&call->children[index].content);
        if (param == nullptr || param->index != index) return false;
    }
    return true;
}

#undef DEFAULT_FUNCTION_ENUMERATOR_TEMPLATE
#undef DEFAULT_FUNCTION_ENUMERATOR

#endif
