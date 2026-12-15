#include "infrastructure/boolean_constant_callable.hpp"


boolean_constant_callable::boolean_constant_callable(bool value)
    : value_(value) {}

bool boolean_constant_callable::operator()(record&, size_t&, const std::vector<bool>&) const {
    return value_;
}
