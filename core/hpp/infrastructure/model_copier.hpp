#ifndef MODEL_COPIER_HPP
#define MODEL_COPIER_HPP

#include <map>
#include <memory>
#include <variant>
#include "value_objects/expression.hpp"
#include "value_objects/function_definition.hpp"
#include "value_objects/node.hpp"

// Copies a model deeply: its expression, and the expression of every helper it reaches, each copied once however
// often it is called, so later moves on the model change nothing of the copy. A primitive is shared, not copied.
template<typename IMakeDefinition>
struct model_copier {
    model_copier(IMakeDefinition& make_definition);
    std::shared_ptr<const function_definition> copy_model(const function_definition& model);
private:
    using copies_t = std::map<const function_definition*, std::shared_ptr<const function_definition>>;
    std::shared_ptr<const function_definition> copy_definition(const function_definition& definition,
                                                               copies_t& copies);
    IMakeDefinition& make_definition_;
};

#define MODEL_COPIER_TEMPLATE template<typename IMakeDefinition>
#define MODEL_COPIER model_copier<IMakeDefinition>

MODEL_COPIER_TEMPLATE
MODEL_COPIER::model_copier(IMakeDefinition& make_definition)
    : make_definition_(make_definition) {}

MODEL_COPIER_TEMPLATE
std::shared_ptr<const function_definition> MODEL_COPIER::copy_model(const function_definition& model) {
    copies_t copies;
    return copy_definition(model, copies);
}

// The definition with a copy of its expression, every helper it calls copied the same way.
MODEL_COPIER_TEMPLATE
std::shared_ptr<const function_definition> MODEL_COPIER::copy_definition(const function_definition& definition,
                                                                         copies_t& copies) {
    const std::shared_ptr<expression> copied = std::make_shared<expression>(*definition.expression);
    for (auto& [id, found] : copied->nodes) {
        node::call* const call = std::get_if<node::call>(&found.content);
        if (call == nullptr || call->definition->expression == nullptr) continue;
        const function_definition* const callee = call->definition.get();
        if (!copies.contains(callee)) copies[callee] = copy_definition(*callee, copies);
        call->definition = copies.at(callee);
    }
    return make_definition_.make_definition(definition.name, copied);
}

#undef MODEL_COPIER_TEMPLATE
#undef MODEL_COPIER

#endif
