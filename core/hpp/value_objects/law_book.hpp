#ifndef LAW_BOOK_HPP
#define LAW_BOOK_HPP

#include <vector>
#include "value_objects/law.hpp"

// A domain's laws, in two kinds: those that never grow the syntax they rewrite, and those that do. Holds terms, so it
// has no `operator<=>`.
struct law_book {
    std::vector<law> nongrowing;
    std::vector<law> growing;
};

#endif
