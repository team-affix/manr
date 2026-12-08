#ifndef LIST_PRINTER_HPP
#define LIST_PRINTER_HPP

#include <any>
#include <string>

// Prints a list as `[1, 2, 3]`: the list type's format.
struct list_printer {
    std::string operator()(const std::any& printed) const;
};

#endif
