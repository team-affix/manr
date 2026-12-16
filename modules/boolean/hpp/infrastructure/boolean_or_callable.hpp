#ifndef BOOLEAN_OR_CALLABLE_HPP
#define BOOLEAN_OR_CALLABLE_HPP

#include <cstddef>
#include <vector>
#include "value_objects/columns.hpp"
#include "value_objects/evaluation.hpp"

// The callable of `or`, on every row at once.
struct boolean_or_callable {
    std::vector<bool> operator()(record& owner, size_t& remaining_steps, const columns& arguments) const;
};

#endif
