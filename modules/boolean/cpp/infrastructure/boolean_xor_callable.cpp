#include "infrastructure/boolean_xor_callable.hpp"


bool boolean_xor_callable::operator()(record&, size_t&, const std::vector<bool>& arguments) const {
    return arguments[0] != arguments[1];
}
