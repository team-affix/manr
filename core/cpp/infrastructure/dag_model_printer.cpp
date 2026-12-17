#include "infrastructure/dag_model_printer.hpp"
#include <algorithm>
#include <variant>
#include "value_objects/node.hpp"

std::string dag_model_printer::print_model(const function_definition& model) const {
    list_t listed{&model};
    names_t names;
    std::string printed;
    const std::vector<std::string> roots = print_expression(*model.expression, printed, listed, names);
    for (size_t index = 0; index < roots.size(); ++index)
        printed += "y" + std::to_string(index) + " = " + roots[index] + "\n";
    for (size_t index = 1; index < listed.size(); ++index) {
        const function_definition& definition = *listed[index];
        const expression& e = *definition.expression;
        std::string head = definition.name + "(";
        for (size_t param = 0; param < e.parameter_count; ++param)
            head += (param == 0 ? "x" : ", x") + std::to_string(param);
        const std::vector<std::string> body = print_expression(e, printed, listed, names);
        printed += head + ") = " + body.front() + "\n";
    }
    return printed;
}

// Prints the shared nodes of one expression, on their own lines, and returns the text of each root, which reads them
// by name.
std::vector<std::string> dag_model_printer::print_expression(const expression& e, std::string& printed, list_t& listed,
                                                names_t& names) const {
    counts_t reads;
    for (const auto& [id, read] : e.nodes) {
        const node::call* const call = std::get_if<node::call>(&read.content);
        if (call == nullptr) continue;
        for (const node_id child : call->children)
            ++reads[child];
    }
    for (const node_id root : e.roots)
        ++reads[root];
    std::vector<std::string> roots;
    for (const node_id root : e.roots)
        roots.push_back(print_node(e, root, reads, printed, listed, names));
    return roots;
}

// Recursive.
std::string dag_model_printer::print_node(const expression& e, node_id id, const counts_t& reads,
                                          std::string& printed, list_t& listed, names_t& names) const {
    const auto named = names.find(id);
    if (named != names.end()) return named->second;
    const node& read = e.nodes.at(id);
    const node::param* const param = std::get_if<node::param>(&read.content);
    if (param != nullptr) return "x" + std::to_string(param->index);
    const node::call& call = std::get<node::call>(read.content);
    const bool listed_already = std::find(listed.begin(), listed.end(), call.definition.get()) != listed.end();
    if (call.definition->expression != nullptr && !listed_already) listed.push_back(call.definition.get());
    if (call.children.empty()) return call.definition->name;
    std::string text = call.definition->name + "(";
    for (size_t index = 0; index < call.children.size(); ++index)
        text += (index == 0 ? "" : ", ") + print_node(e, call.children[index], reads, printed, listed, names);
    text += ")";
    const auto count = reads.find(id);
    const bool shared = count != reads.end() && count->second > 1;
    if (!shared) return text;
    const std::string name = "s" + std::to_string(names.size());
    names.emplace(id, name);
    printed += name + " = " + text + "\n";
    return name;
}
