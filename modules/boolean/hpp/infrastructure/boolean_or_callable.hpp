#ifndef BOOLEAN_OR_CALLABLE_HPP
#define BOOLEAN_OR_CALLABLE_HPP

#include <any>
#include <cstddef>
#include "value_objects/evaluation.hpp"

// The callable of `or`.
struct boolean_or_callable {
    std::any operator()(record& owner, size_t& remaining_steps, const std::any* arguments) const;
};

#endif
