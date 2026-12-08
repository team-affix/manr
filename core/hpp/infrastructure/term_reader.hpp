#ifndef TERM_READER_HPP
#define TERM_READER_HPP

#include "value_objects/expression.hpp"
#include "value_objects/node_id.hpp"
#include "value_objects/term.hpp"

// Reads an expression's tree back as a term: the mirror image of the term writer.
struct term_reader {
    term read_term(const expression& read) const;
private:
    term read_node(const expression& read, node_id id) const;
};

#endif
