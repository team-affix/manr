#ifndef VALUE_HPP
#define VALUE_HPP

#include <any>
#include "value_objects/value_type.hpp"

// A runtime value: a payload of any C++ type, and the type that compares and hashes it. Two values are equal when
// they point to the same type and that type's `equals` says so. The payload cannot be compared generically, so a value
// has no `operator<=>`.
struct value {
    std::any payload;
    const value_type* type;
};

#endif
