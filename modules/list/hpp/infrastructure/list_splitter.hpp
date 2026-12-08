#ifndef LIST_SPLITTER_HPP
#define LIST_SPLITTER_HPP

#include <any>
#include <optional>
#include "value_objects/value_split.hpp"

// Splits a list into its head and its tail; the empty list does not split.
struct list_splitter {
    std::optional<value_split> split_value(const std::any& split) const;
};

#endif
