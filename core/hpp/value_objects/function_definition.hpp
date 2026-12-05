#ifndef FUNCTION_DEFINITION_HPP
#define FUNCTION_DEFINITION_HPP

#include <any>
#include <functional>
#include <string>
#include <variant>
#include "value_objects/context_id.hpp"
#include "value_objects/function_signature.hpp"

// What a call node can point to: the name it prints as, its signature, and how it runs. A primitive runs a callable
// that computes the result from the argument values (`signature.parameter_types.size()` of them); a body runs the
// syntax the function pool holds under its ID. A definition never changes and its address is its identity, so it is
// never compared itself and has no `operator<=>`.
struct function_definition {
    using primitive = std::function<std::any(const std::any* args)>;

    std::string name;
    function_signature signature;
    std::variant<primitive, context_id> implementation;
};

#endif
