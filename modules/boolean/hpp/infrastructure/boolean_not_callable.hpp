#ifndef BOOLEAN_NOT_CALLABLE_HPP
#define BOOLEAN_NOT_CALLABLE_HPP

#include <any>
#include <cstddef>
#include "value_objects/evaluation.hpp"

// The callable of `not`.
struct boolean_not_callable {
    std::any operator()(record& owner, size_t& remaining_steps, const std::any* arguments) const;
};

#endif
