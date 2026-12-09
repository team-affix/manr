#ifndef LOOP_SPLITTER_HPP
#define LOOP_SPLITTER_HPP

#include <any>
#include <optional>
#include "value_objects/recursion_value_split.hpp"

// Splits a positive count into itself and the count one less; a count of zero or less does not split.
struct loop_splitter {
    std::optional<recursion_value_split> split_value(const std::any& split) const;
};

#endif
