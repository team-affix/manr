#include "infrastructure/boolean_and_callable.hpp"


std::vector<bool> boolean_and_callable::operator()(record&, size_t&, const columns& arguments) const {
    std::vector<bool> given(arguments.row_count);
    for (size_t row = 0; row < arguments.row_count; ++row)
        given[row] = arguments.bits[0][row] && arguments.bits[1][row];
    return given;
}
