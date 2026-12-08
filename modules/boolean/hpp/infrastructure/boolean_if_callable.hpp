#ifndef BOOLEAN_IF_CALLABLE_HPP
#define BOOLEAN_IF_CALLABLE_HPP

#include <any>
#include <cstddef>
#include "value_objects/evaluation.hpp"

// The callable of `if`: the second argument if the first is true, else the third. Both are
// evaluated: a call's children always are.
struct boolean_if_callable {
    std::any operator()(record& owner, size_t& remaining_steps, const std::any* arguments) const;
};

#endif
