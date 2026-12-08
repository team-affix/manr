#include "infrastructure/text_reverse_callable.hpp"

#include <string>

std::any text_reverse_callable::operator()(record&, size_t&, const std::any* arguments) const {
    const std::string& reversed = std::any_cast<const std::string&>(arguments[0]);
    return std::any(std::string(reversed.rbegin(), reversed.rend()));
}
