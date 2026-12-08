#ifndef TYPE_HPP
#define TYPE_HPP

#include <compare>
#include <typeindex>
#include <variant>
#include "value_objects/function_signature.hpp"

// The type of a value: a base type, which is the C++ type of the payload, or a function type, which is a signature of
// types. Types are interned in the type pool and then named by address, so a function type refers to its parts and no
// type contains itself.
struct type {
    std::variant<std::type_index, function_signature> content;
    auto operator<=>(const type&) const = default;
};

#endif
