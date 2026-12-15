#ifndef BOOLEAN_OR_CALLABLE_HPP
#define BOOLEAN_OR_CALLABLE_HPP

#include <cstddef>
#include <vector>
#include "value_objects/evaluation.hpp"

// The callable of `or`.
struct boolean_or_callable {
    bool operator()(record& owner, size_t& remaining_steps, const std::vector<bool>& arguments) const;
};

#endif
