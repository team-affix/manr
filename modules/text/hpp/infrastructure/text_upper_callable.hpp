#ifndef TEXT_UPPER_CALLABLE_HPP
#define TEXT_UPPER_CALLABLE_HPP

#include <any>
#include <cstddef>
#include "value_objects/evaluation.hpp"

// The callable of `upper`: a text with its ASCII letters in upper case.
struct text_upper_callable {
    std::any operator()(record& owner, size_t& remaining_steps, const std::any* arguments) const;
};

#endif
