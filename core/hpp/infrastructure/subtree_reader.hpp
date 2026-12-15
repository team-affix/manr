#ifndef SUBTREE_READER_HPP
#define SUBTREE_READER_HPP

#include "value_objects/expression.hpp"
#include "value_objects/node_id.hpp"
#include "value_objects/term.hpp"

// Reads the subtree under a node of an expression back as a term: the mirror image of writing a term.
struct subtree_reader {
    term read_subtree(const expression& read, node_id id) const;
};

#endif
