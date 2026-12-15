#include "infrastructure/helper_finder.hpp"
#include <algorithm>
#include <variant>


std::vector<std::shared_ptr<const function_definition>> helper_finder::find_helpers(const expression& model) const {
    std::vector<std::shared_ptr<const function_definition>> found;
    visit_expression(model, found);
    return found;
}

// Recursive: one level per helper reached.
void helper_finder::visit_expression(const expression& visited,
                                     std::vector<std::shared_ptr<const function_definition>>& found) const {
    for (const auto& [id, inner] : visited.nodes) {
        const node::call* call = std::get_if<node::call>(&inner.content);
        if (call == nullptr || call->definition->expression == nullptr) continue;
        const bool found_already = std::find(found.begin(), found.end(), call->definition) != found.end();
        if (found_already) continue;
        found.push_back(call->definition);
        visit_expression(*call->definition->expression, found);
    }
}
