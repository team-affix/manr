#ifndef BOOLEAN_NOT_CALLABLE_HPP
#define BOOLEAN_NOT_CALLABLE_HPP

#include <cstddef>
#include <vector>
#include "value_objects/evaluation.hpp"

// The callable of `not`.
struct boolean_not_callable {
    bool operator()(record& owner, size_t& remaining_steps, const std::vector<bool>& arguments) const;
};

#endif
