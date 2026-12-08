#include "infrastructure/boolean_printer.hpp"


std::string boolean_printer::operator()(const std::any& printed) const {
    return std::any_cast<bool>(printed) ? "true" : "false";
}
