#ifndef CALL_SITE_HPP
#define CALL_SITE_HPP

#include <compare>
#include "value_objects/node_id.hpp"

struct invocation;

// Where an invocation was made: the invocation whose record owns it, and the node of that record. The caller of a
// root, which no record owns, is null.
struct call_site {
    invocation* caller;
    node_id node;
    auto operator<=>(const call_site&) const = default;
};

#endif
