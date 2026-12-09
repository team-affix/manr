#include "infrastructure/integer_digit_splitter.hpp"

integer_digit_splitter::integer_digit_splitter(integer base)
    : base_(std::move(base)) {}

std::optional<recursion_value_split> integer_digit_splitter::split_value(const std::any& split) const {
    const integer& number = std::any_cast<const integer&>(split);
    if (number <= 0) return std::nullopt;
    return recursion_value_split{.fields = {std::any(integer(number % base_))},
                                 .children = {std::any(integer(number / base_))}};
}
