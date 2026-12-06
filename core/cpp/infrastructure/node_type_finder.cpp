#include "infrastructure/node_type_finder.hpp"

#include <variant>
#include "value_objects/function_signature.hpp"
#include "value_objects/node.hpp"

const type* node_type_finder::find_type(const body& syntax, node_id id) const {
    const node& e = syntax.get_node(id);
    if (const node::param* param = std::get_if<node::param>(&e.content))
        return syntax.get_parameter_types().at(param->index);
    if (const node::reference* reference = std::get_if<node::reference>(&e.content))
        return reference->definition->function_type;
    const node::call& call = std::get<node::call>(e.content);
    return std::get<function_signature>(call.definition->function_type->content).return_type;
}
