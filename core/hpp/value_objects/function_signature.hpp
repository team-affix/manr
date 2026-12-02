#ifndef FUNCTION_SIGNATURE_HPP
#define FUNCTION_SIGNATURE_HPP

#include <compare>
#include <vector>
#include "value_objects/value_type.hpp"

// The types a function takes and the type it returns.
struct function_signature {
    std::vector<const value_type*> parameter_types;
    const value_type* return_type;
    auto operator<=>(const function_signature&) const = default;
};

#endif
