#ifndef TYPE_POOL_HPP
#define TYPE_POOL_HPP

#include <unordered_set>
#include "infrastructure/type_hasher.hpp"
#include "value_objects/type.hpp"

// Interns types: equal types get one address, which stays valid for the pool's life. A function type is interned
// after its parts, since it names them by address.
struct type_pool {
    type_pool();
    const type* intern(type interned);
private:
    using set_t = std::unordered_set<type, type_hasher>;

    set_t types_;
};

#endif
