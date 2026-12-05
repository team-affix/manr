#ifndef FUNCTION_VALUE_HPP
#define FUNCTION_VALUE_HPP

#include <any>
#include <vector>
#include "value_objects/function_definition.hpp"

// A function as a value: the definition it applies, and the arguments captured so far by partial application, which
// come before the arguments it is applied to. It travels between nodes inside a `std::any` like any other value.
// Function values are not canonical and are never compared, so it has no `operator<=>`.
struct function_value {
    const function_definition* definition;
    std::vector<std::any> captured;
};

#endif
