#include "infrastructure/cut_input_finder.hpp"

#include <algorithm>
#include <variant>
#include "debug_assert.hpp"

cut_inputs cut_input_finder::find_inputs(const cut& c) const {
    const bool top_is_outside = std::find(c.frontier.begin(), c.frontier.end(), c.top) != c.frontier.end();
    DEBUG_ASSERT(!top_is_outside);
    cut_inputs found{.edges = {}, .reads_arguments = false};
    visit(c, c.top, found);
    return found;
}

void cut_input_finder::visit(const cut& c, const node* e, cut_inputs& found) {
    const bool outside = std::find(c.frontier.begin(), c.frontier.end(), e) != c.frontier.end();
    if (outside) {
        const bool seen = std::find(found.edges.begin(), found.edges.end(), e) != found.edges.end();
        if (!seen) found.edges.push_back(e);
        return;
    }

    const node::call* call = std::get_if<node::call>(&e->content);
    const bool leaf = call == nullptr || call->children.empty();
    if (leaf) {
        found.reads_arguments = true;
        return;
    }

    for (const node* child : call->children)
        visit(c, child, found);
}
