#ifndef DAG_LAW_MATCHER_HPP
#define DAG_LAW_MATCHER_HPP

#include <algorithm>
#include <cstddef>
#include <map>
#include <optional>
#include <unordered_set>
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

// Matches a law's pattern at a node of shared syntax, giving the cut the pattern covers and the rewrite over the cut's
// inputs, or nothing. A call of the pattern matches a call of the same definition whose children match in turn; a
// variable matches any node, which becomes one of the cut's frontier nodes, each node once, in the order a walk from
// the root first meets it, which is the order of the cut's inputs. A variable reads the input of the node it first
// matched; a variable named twice whose second match is another node makes that node one more input, and the one rule
// decides whether they agree. A node a pattern call covers on one path and a variable matches on another would be both
// inside the cut and one of its inputs, so that is no match. A pattern that is a variable alone covers the node itself,
// its children its inputs, and reads it as its own content over them, written as a new node in its place.
struct dag_law_matcher {
    std::optional<law_match> match_law(expression& e, node_id id, const law& matched) const;
private:
    // What a match has found so far: the nodes the pattern's calls cover, the frontier, and each variable's input.
    struct matching {
        std::unordered_set<node_id> covered;
        std::vector<node_id> frontier;
        std::map<size_t, term> bound;
    };
    static size_t find_input(std::vector<node_id>& frontier, node_id id);
    bool match_node(const expression& e, node_id id, const term& pattern, matching& matched) const;
    term read_node(const expression& e, node_id id, std::vector<node_id>& frontier) const;
    term bind_term(const term& rewrite, const std::map<size_t, term>& bound) const;
};

#endif
