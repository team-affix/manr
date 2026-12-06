#ifndef TYPE_HASHER_HPP
#define TYPE_HASHER_HPP

#include <cstddef>
#include "value_objects/type.hpp"

// Hashes a type by its content: a base type by its C++ type, a function type by the addresses of its parts, which are
// interned already.
struct type_hasher {
    size_t operator()(const type& hashed) const;
};

#endif
