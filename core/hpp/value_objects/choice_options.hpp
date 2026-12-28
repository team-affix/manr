#ifndef CHOICE_OPTIONS_HPP
#define CHOICE_OPTIONS_HPP

#include <compare>
#include <cstddef>
#include <vector>

// The options of one choice, numbered from 0: `count` of them, every one as likely, or, when there are weights, one for
// each weight, as likely as its weight is of their total. An option of no weight is no option. The weights say how
// likely each option is when the choice is made at random, nothing more: whoever chooses may read them or not.
struct choice_options {
    size_t count;
    std::vector<size_t> weights;
    auto operator<=>(const choice_options&) const = default;
};

#endif
