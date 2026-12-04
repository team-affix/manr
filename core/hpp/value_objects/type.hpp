#ifndef TYPE_HPP
#define TYPE_HPP

#include <any>
#include <cstddef>
#include <functional>

// How two values of one type are compared and hashed. Made by the domain that defines the type and stored in the type
// table under the type's C++ `std::type_index`. Holds callables, so it has no `operator<=>`.
struct type {
    std::function<bool(const std::any&, const std::any&)> equals;
    std::function<size_t(const std::any&)> hash;
};

#endif
