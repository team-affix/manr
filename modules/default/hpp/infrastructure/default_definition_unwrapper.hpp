#ifndef DEFAULT_DEFINITION_UNWRAPPER_HPP
#define DEFAULT_DEFINITION_UNWRAPPER_HPP

#include <memory>
#include "value_objects/function_definition.hpp"

// Unwraps a definition whose body only hands its parameters, in order, to a call of another definition: f(x, y) =
// g(x, y) is g. Any other definition, a primitive among them, is itself.
struct default_definition_unwrapper {
    std::shared_ptr<const function_definition> unwrap_definition(
        const std::shared_ptr<const function_definition>& unwrapped) const;
};

#endif
