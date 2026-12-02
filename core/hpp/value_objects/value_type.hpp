#ifndef VALUE_TYPE_HPP
#define VALUE_TYPE_HPP

#include <any>
#include <cstddef>
#include <functional>

// A runtime type: how two payloads of that type are compared and hashed. There is one per type, made by the domain
// that defines the type, and every value of the type points to it. Its address is its identity, so it is never
// compared itself and has no `operator<=>`.
struct value_type {
    std::function<bool(const std::any&, const std::any&)> equals;
    std::function<size_t(const std::any&)> hash;
};

#endif
