#include "infrastructure/boolean_and_callable.hpp"


std::any boolean_and_callable::operator()(record&, size_t&, const std::any* arguments) const {
    return std::any(std::any_cast<bool>(arguments[0]) && std::any_cast<bool>(arguments[1]));
}
