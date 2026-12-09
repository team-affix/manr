#include "infrastructure/default_definition_unwrapper.hpp"

#include <cstddef>
#include <variant>
#include "value_objects/expression.hpp"
#include "value_objects/node.hpp"

std::shared_ptr<const function_definition> default_definition_unwrapper::unwrap_definition(
    const std::shared_ptr<const function_definition>& unwrapped) const {
    if (unwrapped->expression == nullptr) return unwrapped;
    const expression& body = *unwrapped->expression;
    const node::call* call = std::get_if<node::call>(&body.nodes.at(body.root).content);
    if (call == nullptr || call->children.size() != body.parameter_types.size()) return unwrapped;
    for (size_t index = 0; index < call->children.size(); ++index) {
        const node::param* param = std::get_if<node::param>(&body.nodes.at(call->children[index]).content);
        if (param == nullptr || param->index != index) return unwrapped;
    }
    return call->definition;
}
