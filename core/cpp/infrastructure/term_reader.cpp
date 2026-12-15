#include "infrastructure/term_reader.hpp"

#include <variant>
#include <vector>
#include "value_objects/node.hpp"

std::vector<term> term_reader::read_terms(const expression& read) const {
    std::vector<term> read_roots;
    for (const node_id root : read.roots)
        read_roots.push_back(read_node(read, root));
    return read_roots;
}

term term_reader::read_node(const expression& read, node_id id) const {
    const node& found = read.nodes.at(id);
    const node::param* const param = std::get_if<node::param>(&found.content);
    if (param != nullptr) return term{.content = term::param{.index = param->index}};
    const node::call& call = std::get<node::call>(found.content);
    std::vector<term> children;
    for (const node_id child : call.children)
        children.push_back(read_node(read, child));
    return term{.content = term::call{.definition = call.definition, .children = std::move(children)}};
}
