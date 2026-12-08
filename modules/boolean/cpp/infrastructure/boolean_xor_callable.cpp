#include "infrastructure/boolean_xor_callable.hpp"


std::any boolean_xor_callable::operator()(record&, size_t&, const std::any* arguments) const {
    return std::any(std::any_cast<bool>(arguments[0]) != std::any_cast<bool>(arguments[1]));
}
