#ifndef TEXT_PRINTER_HPP
#define TEXT_PRINTER_HPP

#include <any>
#include <string>

// Prints a text in double quotes: the text type's format.
struct text_printer {
    std::string operator()(const std::any& printed) const;
};

#endif
