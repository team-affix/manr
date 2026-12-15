#ifndef LAW_MATCH_HPP
#define LAW_MATCH_HPP

#include "value_objects/cut.hpp"
#include "value_objects/term.hpp"

// Where a law matched: the cut its pattern covers, every variable's subtree outside it, and the law's rewrite over the
// cut's inputs, ready to be written in its place. Holds a term, so it has no `operator<=>`.
struct law_match {
    ::cut cut;
    term rewrite;
};

#endif
