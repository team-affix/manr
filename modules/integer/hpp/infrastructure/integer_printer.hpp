#ifndef INTEGER_PRINTER_HPP
#define INTEGER_PRINTER_HPP

#include <any>
#include <string>

// Prints an integer in decimal: the integer type's format.
struct integer_printer {
    std::string operator()(const std::any& printed) const;
};

#endif
