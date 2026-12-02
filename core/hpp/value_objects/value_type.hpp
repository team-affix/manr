#ifndef VALUE_TYPE_HPP
#define VALUE_TYPE_HPP

#include <any>
#include <cstddef>
#include <functional>

// How two values of one type are compared and hashed. Made by the domain that defines the type and stored in the value
// type table under the type's C++ `std::type_index`. Holds callables, so it has no `operator<=>`.
struct value_type {
    std::function<bool(const std::any&, const std::any&)> equals;
    std::function<size_t(const std::any&)> hash;
};

#endif
