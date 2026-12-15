#ifndef FINGERPRINT_FINDER_HPP
#define FINGERPRINT_FINDER_HPP

#include <cstddef>
#include <optional>
#include "value_objects/fingerprint.hpp"
#include "value_objects/function_definition.hpp"

// The most inputs a function may take for its fingerprint to be found, unless the caller says otherwise: finding it
// calls the function on every assignment of them.
inline constexpr size_t k_core_default_max_fingerprint_inputs = 10;

// Finds a function's fingerprint by calling it on every assignment of its inputs, into scratch. An input bears on the
// output by how often the output is true where it is true, then by how often flipping it flips the output; inputs
// that never flip it are dropped, and the rest are sorted by those two counts, ties in input order, so a function
// gives the same table whatever order it takes its inputs in, unless two inputs tie and are not interchangeable.
// Finds none for a function that ignores every input, takes too many, or fails on an assignment.
struct fingerprint_finder {
    fingerprint_finder(size_t max_inputs = k_core_default_max_fingerprint_inputs);
    std::optional<fingerprint> find_fingerprint(const function_definition& definition) const;
private:
    size_t max_inputs_;
};

#endif
