#include "infrastructure/integer_if_callable.hpp"


std::any integer_if_callable::operator()(record&, size_t&, const std::any* arguments) const {
    return std::any_cast<bool>(arguments[0]) ? arguments[1] : arguments[2];
}
