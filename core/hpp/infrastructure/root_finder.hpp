#ifndef ROOT_FINDER_HPP
#define ROOT_FINDER_HPP

#include "infrastructure/invocation.hpp"

// Finds the invocation at the top of the calls that led to an invocation: the one no record owns. For an accepted
// invocation that is its data row.
struct root_finder {
    invocation* find_root(invocation& from) const;
};

#endif
