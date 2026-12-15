#include "infrastructure/boolean_or_callable.hpp"


bool boolean_or_callable::operator()(record&, size_t&, const std::vector<bool>& arguments) const {
    return arguments[0] || arguments[1];
}
