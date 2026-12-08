#ifndef BOOLEAN_PRINTER_HPP
#define BOOLEAN_PRINTER_HPP

#include <any>
#include <string>

// Prints a truth value as `true` or `false`: the boolean type's format.
struct boolean_printer {
    std::string operator()(const std::any& printed) const;
};

#endif
