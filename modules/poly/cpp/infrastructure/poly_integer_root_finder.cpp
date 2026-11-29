#include "infrastructure/poly_integer_root_finder.hpp"

std::optional<integer> poly_integer_root_finder::find_integer_root(const integer& value, uint32_t degree) const {
    const bool even = degree % 2 == 0;
    if (value == 0 || (even && value < 0))
        return std::nullopt;
    const integer magnitude = boost::multiprecision::abs(value);
    integer low = 1;
    integer high = integer(1) << (boost::multiprecision::msb(magnitude) / degree + 1);
    while (low <= high) {
        const integer middle = (low + high) / 2;
        const integer raised = boost::multiprecision::pow(middle, degree);
        if (raised == magnitude)
            return value < 0 ? integer(-middle) : middle;
        if (raised < magnitude) low = middle + 1;
        else high = middle - 1;
    }
    return std::nullopt;
}
