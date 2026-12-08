#ifndef TEXT_CONCAT_CALLABLE_HPP
#define TEXT_CONCAT_CALLABLE_HPP

#include <any>
#include <cstddef>
#include "value_objects/evaluation.hpp"

// The callable of `concat`: two texts, one after the other.
struct text_concat_callable {
    std::any operator()(record& owner, size_t& remaining_steps, const std::any* arguments) const;
};

#endif
