#ifndef INTEGER_PAIR_PRINTER_HPP
#define INTEGER_PAIR_PRINTER_HPP

#include <any>
#include <string>

// Prints an integer pair as (first, second): the pair type's format.
struct integer_pair_printer {
    std::string operator()(const std::any& printed) const;
};

#endif
