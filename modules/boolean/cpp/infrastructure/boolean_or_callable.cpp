#include "infrastructure/boolean_or_callable.hpp"


std::vector<bool> boolean_or_callable::operator()(record&, size_t&, const columns& arguments) const {
    std::vector<bool> given(arguments.row_count);
    for (size_t row = 0; row < arguments.row_count; ++row)
        given[row] = arguments.bits[0][row] || arguments.bits[1][row];
    return given;
}
