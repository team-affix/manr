#include "infrastructure/boolean_not_callable.hpp"


bool boolean_not_callable::operator()(record&, size_t&, const std::vector<bool>& arguments) const {
    return !arguments[0];
}
