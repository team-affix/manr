#include "infrastructure/dag_law_matcher.hpp"

std::optional<law_match> dag_law_matcher::match_law(expression& e, node_id id, const law& matched) const {
    matching found{.covered = {}, .frontier = {}, .bound = {}};
    const term::param* const whole = std::get_if<term::param>(&matched.pattern.content);
    if (whole != nullptr) found.bound.emplace(whole->index, read_node(e, id, found.frontier));
    else if (!match_node(e, id, matched.pattern, found)) return std::nullopt;
    return law_match{.cut = cut{.expression = &e, .root = id, .frontier = std::move(found.frontier)},
                     .rewrite = bind_term(matched.rewrite, found.bound)};
}

// The input a frontier node is: its place in the frontier, where it is put if it is met for the first time.
size_t dag_law_matcher::find_input(std::vector<node_id>& frontier, node_id id) {
    const auto found = std::find(frontier.begin(), frontier.end(), id);
    if (found != frontier.end()) return static_cast<size_t>(found - frontier.begin());
    frontier.push_back(id);
    return frontier.size() - 1;
}

// Whether the syntax under the node has the pattern's shape, binding each variable met first to its node's input.
// Recursive.
bool dag_law_matcher::match_node(const expression& e, node_id id, const term& pattern, matching& matched) const {
    const term::param* const variable = std::get_if<term::param>(&pattern.content);
    if (variable != nullptr) {
        if (matched.covered.contains(id)) return false;
        const size_t input = find_input(matched.frontier, id);
        matched.bound.emplace(variable->index, term{.content = term::param{.index = input}});
        return true;
    }
    const term::call& pattern_call = std::get<term::call>(pattern.content);
    const node::call* const call = std::get_if<node::call>(&e.nodes.at(id).content);
    if (call == nullptr || call->definition != pattern_call.definition) return false;
    if (call->children.size() != pattern_call.children.size()) return false;
    const bool input = std::find(matched.frontier.begin(), matched.frontier.end(), id) != matched.frontier.end();
    if (input) return false;
    matched.covered.insert(id);
    for (size_t index = 0; index < call->children.size(); ++index)
        if (!match_node(e, call->children[index], pattern_call.children[index], matched)) return false;
    return true;
}

// A node as a term over its children, each an input: a param reads the expression's argument of its index (a cut of a
// leaf has no edges and reads the arguments).
term dag_law_matcher::read_node(const expression& e, node_id id, std::vector<node_id>& frontier) const {
    const node& read = e.nodes.at(id);
    if (const node::param* const param = std::get_if<node::param>(&read.content))
        return term{.content = term::param{.index = param->index}};
    const node::call& call = std::get<node::call>(read.content);
    term::call made{.definition = call.definition, .children = {}};
    for (const node_id child : call.children)
        made.children.push_back(term{.content = term::param{.index = find_input(frontier, child)}});
    return term{.content = std::move(made)};
}

// The rewrite with each variable replaced by what it is bound to. Recursive.
term dag_law_matcher::bind_term(const term& rewrite, const std::map<size_t, term>& bound) const {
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
