#include "infrastructure/text_concat_callable.hpp"

#include <string>

std::any text_concat_callable::operator()(record&, size_t&, const std::any* arguments) const {
    return std::any(std::any_cast<const std::string&>(arguments[0]) + std::any_cast<const std::string&>(arguments[1]));
}
