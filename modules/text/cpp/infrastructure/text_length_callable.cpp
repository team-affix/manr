#include "infrastructure/text_length_callable.hpp"

#include <string>
#include "value_objects/integer.hpp"

std::any text_length_callable::operator()(record&, size_t&, const std::any* arguments) const {
    return std::any(integer(std::any_cast<const std::string&>(arguments[0]).size()));
}
