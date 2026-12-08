#ifndef TEXT_LENGTH_CALLABLE_HPP
#define TEXT_LENGTH_CALLABLE_HPP

#include <any>
#include <cstddef>
#include "value_objects/evaluation.hpp"

// The callable of `text_length`: how many characters a text holds.
struct text_length_callable {
    std::any operator()(record& owner, size_t& remaining_steps, const std::any* arguments) const;
};

#endif
