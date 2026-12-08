#ifndef EXPRESSION_FINDER_HPP
#define EXPRESSION_FINDER_HPP

#include <unordered_set>
#include <vector>
#include "value_objects/expression.hpp"
#include "value_objects/node_id.hpp"

// Finds the expressions an expression reaches through calls and references, itself first, each once. The `ignored`
// nodes are passed over: what only they reach is not found, which tells what removing them would leave unreached.
struct expression_finder {
    std::vector<expression*> find_expressions(expression& from, const std::vector<node_id>& ignored) const;
private:
    using set_t = std::unordered_set<const expression*>;
    using id_set_t = std::unordered_set<node_id>;

    void visit_expression(expression& visited, const id_set_t& ignored, set_t& seen,
                          std::vector<expression*>& found) const;
};

#endif
