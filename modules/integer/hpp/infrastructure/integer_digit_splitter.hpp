#ifndef INTEGER_DIGIT_SPLITTER_HPP
#define INTEGER_DIGIT_SPLITTER_HPP

#include <any>
#include <optional>
#include "value_objects/integer.hpp"
#include "value_objects/recursion_value_split.hpp"

// Splits a positive number in a base into its last digit and the number of its other digits: n into n mod b and
// n div b. Zero or less does not split.
struct integer_digit_splitter {
    integer_digit_splitter(integer base);
    std::optional<recursion_value_split> split_value(const std::any& split) const;
private:
    integer base_;
};

#endif
