#include "infrastructure/boolean_and_callable.hpp"


bool boolean_and_callable::operator()(record&, size_t&, const std::vector<bool>& arguments) const {
    return arguments[0] && arguments[1];
}
