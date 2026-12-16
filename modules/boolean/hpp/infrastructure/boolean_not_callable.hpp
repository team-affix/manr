#ifndef BOOLEAN_NOT_CALLABLE_HPP
#define BOOLEAN_NOT_CALLABLE_HPP

#include <cstddef>
#include <vector>
#include "value_objects/columns.hpp"
#include "value_objects/evaluation.hpp"

// The callable of `not`, on every row at once.
struct boolean_not_callable {
    std::vector<bool> operator()(record& owner, size_t& remaining_steps, const columns& arguments) const;
};

#endif
