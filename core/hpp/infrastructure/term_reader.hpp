#ifndef TERM_READER_HPP
#define TERM_READER_HPP

#include <vector>
#include "value_objects/expression.hpp"
#include "value_objects/node_id.hpp"
#include "value_objects/term.hpp"

// Reads an expression's trees back as terms, one per root in order: the mirror image of the term writer.
struct term_reader {
    std::vector<term> read_terms(const expression& read) const;
private:
    term read_node(const expression& read, node_id id) const;
};

#endif
