#include "infrastructure/type_finder.hpp"

#include <variant>
#include "value_objects/function_definition.hpp"
#include "value_objects/function_signature.hpp"
#include "value_objects/node.hpp"

const type* type_finder::find_type(const expression& e, node_id id) const {
    const node& found = e.nodes.at(id);
    if (const node::param* param = std::get_if<node::param>(&found.content)) return e.parameter_types.at(param->index);
    if (const node::reference* reference = std::get_if<node::reference>(&found.content))
        return reference->definition->function_type;
    const node::call& call = std::get<node::call>(found.content);
    return std::get<function_signature>(call.definition->function_type->content).return_type;
}
