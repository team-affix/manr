#include "infrastructure/text_upper_callable.hpp"

#include <cctype>
#include <string>
#include <utility>

std::any text_upper_callable::operator()(record&, size_t&, const std::any* arguments) const {
    std::string upper = std::any_cast<const std::string&>(arguments[0]);
    for (char& character : upper)
        character = static_cast<char>(std::toupper(static_cast<unsigned char>(character)));
    return std::any(std::move(upper));
}
