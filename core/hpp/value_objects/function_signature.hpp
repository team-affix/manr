#ifndef FUNCTION_SIGNATURE_HPP
#define FUNCTION_SIGNATURE_HPP

#include <compare>
#include <cstddef>

// What a function takes: how many bits. Every value is one bit, so a function takes bits and returns one bit, and
// how many it takes is all that tells two functions' shapes apart.
struct function_signature {
    size_t parameter_count;
    auto operator<=>(const function_signature&) const = default;
};

#endif
