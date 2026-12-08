#ifndef FUNCTION_SIGNATURE_HPP
#define FUNCTION_SIGNATURE_HPP

#include <compare>
#include <vector>

struct type;

// The types a function takes and the type it returns. Types are interned, so they are named and compared by address.
struct function_signature {
    std::vector<const type*> parameter_types;
    const type* return_type;
    auto operator<=>(const function_signature&) const = default;
};

#endif
