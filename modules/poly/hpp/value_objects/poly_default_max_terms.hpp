#ifndef POLY_DEFAULT_MAX_TERMS_HPP
#define POLY_DEFAULT_MAX_TERMS_HPP

#include <cstddef>

// The default of every `max_terms` limit of exact arithmetic on normal forms (the adder, subtractor, multiplier,
// quotient finder) and of the linear factor finder's `max_shifted_terms`: a normal form of this many terms takes well
// under a second to compute and divide.
constexpr size_t k_poly_default_max_terms = 4096;

#endif
