#ifndef TEXT_REVERSE_CALLABLE_HPP
#define TEXT_REVERSE_CALLABLE_HPP

#include <any>
#include <cstddef>
#include "value_objects/evaluation.hpp"

// The callable of `text_reverse`: a text's characters in reverse order.
struct text_reverse_callable {
    std::any operator()(record& owner, size_t& remaining_steps, const std::any* arguments) const;
};

#endif
