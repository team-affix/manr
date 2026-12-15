#ifndef PRIMITIVE_MAKER_HPP
#define PRIMITIVE_MAKER_HPP

#include <cstddef>
#include <memory>
#include <string>
#include "value_objects/function_definition.hpp"

// Makes the definition of a primitive: a domain's own callable, charged one step per call, with no expression.
// Whoever holds the definition keeps it alive; a module holds its primitives.
struct primitive_maker {
    std::shared_ptr<const function_definition> make_primitive(std::string name, size_t parameter_count,
                                                              function_definition::callable_t callable) const;
};

#endif
