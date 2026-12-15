#include "infrastructure/model_printer.hpp"

#include <algorithm>
#include <variant>
#include "value_objects/node.hpp"

std::string model_printer::print_model(const function_definition& model) const {
    list_t listed{&model};
    std::string printed;
    const expression& root_expression = *model.expression;
    for (size_t index = 0; index < root_expression.roots.size(); ++index)
        printed += "y" + std::to_string(index) + " = " + print_node(root_expression, root_expression.roots[index], listed)
                   + "\n";
    for (size_t index = 1; index < listed.size(); ++index) {
        const function_definition& definition = *listed[index];
        const expression& e = *definition.expression;
        printed += definition.name + "(";
        for (size_t param = 0; param < e.parameter_count; ++param)
            printed += (param == 0 ? "x" : ", x") + std::to_string(param);
        printed += ") = " + print_node(e, e.roots.front(), listed) + "\n";
    }
    return printed;
}

std::string model_printer::print_node(const expression& e, node_id id, list_t& listed) const {
    const node& printed = e.nodes.at(id);
    const node::param* param = std::get_if<node::param>(&printed.content);
    if (param != nullptr) return "x" + std::to_string(param->index);
    const node::call& call = std::get<node::call>(printed.content);
    list_definition(*call.definition, listed);
    if (call.children.empty()) return call.definition->name;
    std::string text = call.definition->name + "(";
    for (size_t index = 0; index < call.children.size(); ++index)
        text += (index == 0 ? "" : ", ") + print_node(e, call.children[index], listed);
    return text + ")";
}

// Lists a definition to print later, if it has syntax and is not listed yet.
void model_printer::list_definition(const function_definition& reached, list_t& listed) const {
    const bool listed_already = std::find(listed.begin(), listed.end(), &reached) != listed.end();
    if (reached.expression == nullptr || listed_already) return;
    listed.push_back(&reached);
}
