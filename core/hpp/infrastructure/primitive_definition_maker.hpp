#ifndef PRIMITIVE_DEFINITION_MAKER_HPP
#define PRIMITIVE_DEFINITION_MAKER_HPP

#include <memory>
#include <string>
#include "value_objects/function_definition.hpp"
#include "value_objects/type.hpp"

// Makes the definition of a primitive: a domain's own callable, charged one step per call. Whoever holds the
// definition keeps it alive; a module holds its primitives.
struct primitive_definition_maker {
    std::shared_ptr<const function_definition> make_primitive_definition(std::string name, const type* function_type,
                                                                         function_definition::callable_t callable);
};

#endif
