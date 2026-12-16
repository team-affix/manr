#include "infrastructure/boolean_constant_callable.hpp"


boolean_constant_callable::boolean_constant_callable(bool value)
    : value_(value) {}

std::vector<bool> boolean_constant_callable::operator()(record&, size_t&, const columns& arguments) const {
    return std::vector<bool>(arguments.row_count, value_);
}
