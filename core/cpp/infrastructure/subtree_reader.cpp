#include "infrastructure/subtree_reader.hpp"

#include <variant>
#include <vector>
#include "value_objects/node.hpp"

term subtree_reader::read_subtree(const expression& read, node_id id) const {
    const node& found = read.nodes.at(id);
    const node::param* const param = std::get_if<node::param>(&found.content);
    if (param != nullptr) return term{.content = term::param{.index = param->index}};
    const node::call& call = std::get<node::call>(found.content);
    std::vector<term> children;
    for (const node_id child : call.children)
        children.push_back(read_subtree(read, child));
    return term{.content = term::call{.definition = call.definition, .children = std::move(children)}};
}
