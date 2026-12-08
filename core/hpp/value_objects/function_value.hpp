#ifndef FUNCTION_VALUE_HPP
#define FUNCTION_VALUE_HPP

#include <any>
#include <memory>
#include <vector>
#include "value_objects/function_definition.hpp"

// A function as a value: the definition it applies, which it keeps alive, and the arguments captured so far, which
// come before the arguments it is applied to. It travels inside a `std::any` like any other value. Function values are
// not canonical and are never compared, so it has no `operator<=>`.
struct function_value {
    std::shared_ptr<const function_definition> definition;
    std::vector<std::any> captured;
};

#endif
