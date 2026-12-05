#ifndef CONTEXT_ID_HPP
#define CONTEXT_ID_HPP

#include <cstddef>

// Names a context: a body in the function pool, which maps it to the body's syntax. Handed out by the pool. A
// primitive is no context and has no ID.
using context_id = size_t;

#endif
