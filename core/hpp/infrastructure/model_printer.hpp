#ifndef MODEL_PRINTER_HPP
#define MODEL_PRINTER_HPP

#include <string>
#include <vector>
#include "value_objects/expression.hpp"
#include "value_objects/function_definition.hpp"
#include "value_objects/node_id.hpp"

// Prints a model, one line per output bit, `y<index> = ...`, then every helper it reaches, one per line:
// `f1(x0, x1) = and(x0, x1)`. A param is `x<index>`; a nullary call prints as the definition's name.
struct model_printer {
    std::string print_model(const function_definition& model) const;
private:
    using list_t = std::vector<const function_definition*>;

    std::string print_node(const expression& e, node_id id, list_t& listed) const;
    void list_definition(const function_definition& reached, list_t& listed) const;
};

#endif
