#ifndef HELPER_FINDER_HPP
#define HELPER_FINDER_HPP

#include <memory>
#include <vector>
#include "value_objects/expression.hpp"
#include "value_objects/function_definition.hpp"

// Finds the helpers a model calls, directly or through other helpers: every definition with an expression it reaches,
// each once, in the order first reached.
struct helper_finder {
    std::vector<std::shared_ptr<const function_definition>> find_helpers(const expression& model) const;
private:
    void visit_expression(const expression& visited,
                          std::vector<std::shared_ptr<const function_definition>>& found) const;
};

#endif
