#include "infrastructure/text_printer.hpp"


std::string text_printer::operator()(const std::any& printed) const {
    return "\"" + std::any_cast<const std::string&>(printed) + "\"";
}
