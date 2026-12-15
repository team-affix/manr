#include "infrastructure/expression_finder.hpp"

#include <variant>
#include "value_objects/function_definition.hpp"
#include "value_objects/node.hpp"

std::vector<expression*> expression_finder::find_expressions(expression& from,
                                                             const std::vector<node_id>& ignored) const {
    set_t seen;
    std::vector<expression*> found;
    visit_expression(from, id_set_t(ignored.begin(), ignored.end()), seen, found);
    return found;
}

void expression_finder::visit_expression(expression& visited, const id_set_t& ignored, set_t& seen,
                                         std::vector<expression*>& found) const {
    if (!seen.insert(&visited).second) return;
    found.push_back(&visited);
    for (const auto& [id, inner] : visited.nodes) {
        if (ignored.contains(id)) continue;
        const node::call* call = std::get_if<node::call>(&inner.content);
        if (call == nullptr || call->definition->expression == nullptr) continue;
        visit_expression(*call->definition->expression, ignored, seen, found);
    }
}
