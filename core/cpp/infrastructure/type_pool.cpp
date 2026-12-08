#include "infrastructure/type_pool.hpp"

#include <utility>

type_pool::type_pool()
    : types_() {}

const type* type_pool::intern(type interned) {
    return &*types_.insert(std::move(interned)).first;
}
