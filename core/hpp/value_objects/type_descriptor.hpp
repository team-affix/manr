#ifndef TYPE_DESCRIPTOR_HPP
#define TYPE_DESCRIPTOR_HPP

#include <any>
#include <cstddef>
#include <functional>

// How two values of one base type are compared and hashed. Made by the domain that defines the type and found only in
// the type table. Holds callables, so it has no `operator<=>`.
struct type_descriptor {
    std::function<bool(const std::any&, const std::any&)> equals;
    std::function<size_t(const std::any&)> hash;
};

#endif
