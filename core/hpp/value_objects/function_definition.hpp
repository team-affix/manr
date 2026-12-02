#ifndef FUNCTION_DEFINITION_HPP
#define FUNCTION_DEFINITION_HPP

#include <functional>
#include <string>
#include "value_objects/function_signature.hpp"
#include "value_objects/value.hpp"

// A primitive a call node can point to: the name it prints as, its signature, and the callable that computes its
// value from the argument values (`signature.parameter_types.size()` of them). Made once by the module that defines
// it; its address is its identity, so it is never compared itself and has no `operator<=>`.
struct function_definition {
    std::string name;
    function_signature signature;
    std::function<value(const value* args)> call;
};

#endif
