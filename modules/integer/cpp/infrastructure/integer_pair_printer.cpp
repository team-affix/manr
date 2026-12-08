#include "infrastructure/integer_pair_printer.hpp"

#include "value_objects/integer_pair.hpp"

std::string integer_pair_printer::operator()(const std::any& printed) const {
    const integer_pair& pair = std::any_cast<const integer_pair&>(printed);
    return "(" + pair.first.str() + ", " + pair.second.str() + ")";
}
