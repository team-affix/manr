#include "infrastructure/boolean_not_callable.hpp"


std::any boolean_not_callable::operator()(record&, size_t&, const std::any* arguments) const {
    return std::any(!std::any_cast<bool>(arguments[0]));
}
