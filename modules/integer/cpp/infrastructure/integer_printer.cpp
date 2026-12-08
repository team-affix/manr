#include "infrastructure/integer_printer.hpp"

#include "value_objects/integer.hpp"

std::string integer_printer::operator()(const std::any& printed) const {
    return std::any_cast<const integer&>(printed).str();
}
