#include "infrastructure/boolean_not_callable.hpp"


std::vector<bool> boolean_not_callable::operator()(record&, size_t&, const columns& arguments) const {
    std::vector<bool> given(arguments.row_count);
    for (size_t row = 0; row < arguments.row_count; ++row)
        given[row] = !arguments.bits[0][row];
    return given;
}
