#ifndef LAW_MATCHER_HPP
#define LAW_MATCHER_HPP

#include <cstddef>
#include <map>
#include <optional>
#include <utility>
#include <variant>
#include <vector>
#include "value_objects/cut.hpp"
#include "value_objects/expression.hpp"
#include "value_objects/law.hpp"
#include "value_objects/law_match.hpp"
#include "value_objects/node.hpp"
#include "value_objects/node_id.hpp"
#include "value_objects/term.hpp"
#include "debug_assert.hpp"

// Matches a law's pattern at a node, giving the cut the pattern covers and the rewrite over the cut's inputs, or
// nothing. A call of the pattern matches a call of the same definition whose children match in turn; a variable
// matches any subtree, which becomes one of the cut's edges, left to right, so a variable reads the input of its
// first edge. A pattern that is a variable alone covers the node's whole subtree, which has no edges and reads the
// expression's arguments: the rewrite then holds a copy of the subtree wherever it names the variable.
template<typename IReadSubtree>
struct law_matcher {
    law_matcher(IReadSubtree& read_subtree);
    std::optional<law_match> match_law(expression& e, node_id id, const law& matched) const;
private:
    using bound_t = std::map<size_t, term>;

    bool match_node(const expression& e, node_id id, const term& pattern, std::vector<node_id>& frontier,
                    bound_t& bound) const;
    term bind_term(const term& rewrite, const bound_t& bound) const;

    IReadSubtree& read_subtree_;
};

#define LAW_MATCHER_TEMPLATE template<typename IReadSubtree>
#define LAW_MATCHER law_matcher<IReadSubtree>

LAW_MATCHER_TEMPLATE
LAW_MATCHER::law_matcher(IReadSubtree& read_subtree)
    : read_subtree_(read_subtree) {}

LAW_MATCHER_TEMPLATE
std::optional<law_match> LAW_MATCHER::match_law(expression& e, node_id id, const law& matched) const {
    cut covered{.expression = &e, .root = id, .frontier = {}};
    bound_t bound;
    const term::param* const whole = std::get_if<term::param>(&matched.pattern.content);
    if (whole != nullptr) bound.emplace(whole->index, read_subtree_.read_subtree(e, id));
    else if (!match_node(e, id, matched.pattern, covered.frontier, bound)) return std::nullopt;
    return law_match{.cut = std::move(covered), .rewrite = bind_term(matched.rewrite, bound)};
}

// Whether the subtree under the node has the pattern's shape, binding each variable met first to its edge's input.
LAW_MATCHER_TEMPLATE
bool LAW_MATCHER::match_node(const expression& e, node_id id, const term& pattern, std::vector<node_id>& frontier,
                             bound_t& bound) const {
    const term::param* const variable = std::get_if<term::param>(&pattern.content);
    if (variable != nullptr) {
        bound.emplace(variable->index, term{.content = term::param{.index = frontier.size()}});
        frontier.push_back(id);
        return true;
    }
    const term::call& pattern_call = std::get<term::call>(pattern.content);
    const node::call* const call = std::get_if<node::call>(&e.nodes.at(id).content);
    if (call == nullptr || call->definition != pattern_call.definition) return false;
    if (call->children.size() != pattern_call.children.size()) return false;
    for (size_t index = 0; index < call->children.size(); ++index)
        if (!match_node(e, call->children[index], pattern_call.children[index], frontier, bound)) return false;
    return true;
}

// The rewrite with each variable replaced by what it is bound to.
LAW_MATCHER_TEMPLATE
term LAW_MATCHER::bind_term(const term& rewrite, const bound_t& bound) const {
    const term::param* const variable = std::get_if<term::param>(&rewrite.content);
    if (variable != nullptr) {
        DEBUG_ASSERT(bound.contains(variable->index));
        return bound.at(variable->index);
    }
    const term::call& call = std::get<term::call>(rewrite.content);
    std::vector<term> children;
    for (const term& child : call.children)
        children.push_back(bind_term(child, bound));
    return term{.content = term::call{.definition = call.definition, .children = std::move(children)}};
}

#undef LAW_MATCHER_TEMPLATE
#undef LAW_MATCHER

#endif
