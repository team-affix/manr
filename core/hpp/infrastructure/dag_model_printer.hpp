#ifndef DAG_MODEL_PRINTER_HPP
#define DAG_MODEL_PRINTER_HPP

#include <map>
#include <string>
#include <vector>
#include "value_objects/expression.hpp"
#include "value_objects/function_definition.hpp"
#include "value_objects/node_id.hpp"

// Prints a model of shared syntax so that its text grows with its nodes, not with its paths: every call with children
// that two or more edges read is printed once on its own line, `s<index> = ...`, before its first reader, and read by
// that name; then one line per output bit, `y<index> = ...`; then every helper it reaches, the same way, one line
// each: `f1(x0, x1) = and(x0, x1)`. A param is `x<index>`; a nullary call prints as the definition's name.
struct dag_model_printer {
    std::string print_model(const function_definition& model) const;
private:
    using list_t = std::vector<const function_definition*>;
    using counts_t = std::map<node_id, size_t>;
    using names_t = std::map<node_id, std::string>;

    std::vector<std::string> print_expression(const expression& e, std::string& printed, list_t& listed,
                                              names_t& names) const;
    std::string print_node(const expression& e, node_id id, const counts_t& reads, std::string& printed,
                           list_t& listed, names_t& names) const;
};

#endif
