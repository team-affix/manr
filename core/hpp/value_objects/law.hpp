#ifndef LAW_HPP
#define LAW_HPP

#include "value_objects/term.hpp"

// A law: syntax of the shape `pattern` may be rewritten as `rewrite`. The params of both are the law's variables: a
// variable of the pattern matches any subtree, and the rewrite reads it where it names it. A variable the pattern
// names twice matches two subtrees, and the rewrite reads the first: the one rule, checked when the rewrite is
// written, tells whether they agree. A pattern that is a variable alone matches any node. Holds terms, so it has no
// `operator<=>`.
struct law {
    term pattern;
    term rewrite;
};

#endif
