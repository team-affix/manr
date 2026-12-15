#ifndef TERM_READER_HPP
#define TERM_READER_HPP

#include <vector>
#include "value_objects/expression.hpp"
#include "value_objects/node_id.hpp"
#include "value_objects/term.hpp"

// Reads an expression's trees back as terms, one per root in order: the mirror image of the term writer.
template<typename IReadSubtree>
struct term_reader {
    term_reader(IReadSubtree& read_subtree);
    std::vector<term> read_terms(const expression& read) const;
private:
    IReadSubtree& read_subtree_;
};

#define TERM_READER_TEMPLATE template<typename IReadSubtree>
#define TERM_READER term_reader<IReadSubtree>

TERM_READER_TEMPLATE
TERM_READER::term_reader(IReadSubtree& read_subtree)
    : read_subtree_(read_subtree) {}

TERM_READER_TEMPLATE
std::vector<term> TERM_READER::read_terms(const expression& read) const {
    std::vector<term> read_roots;
    for (const node_id root : read.roots)
        read_roots.push_back(read_subtree_.read_subtree(read, root));
    return read_roots;
}

#undef TERM_READER_TEMPLATE
#undef TERM_READER

#endif
