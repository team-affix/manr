#ifndef NODE_ID_HPP
#define NODE_ID_HPP

#include <cstddef>

// The name of one node. Unique across every body and never reused, so a record keyed by it never has to be re-keyed
// while its node lives, and a stale name finds nothing.
using node_id = size_t;

#endif
