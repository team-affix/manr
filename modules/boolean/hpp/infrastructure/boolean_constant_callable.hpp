#ifndef BOOLEAN_CONSTANT_CALLABLE_HPP
#define BOOLEAN_CONSTANT_CALLABLE_HPP

#include <cstddef>
#include <vector>
#include "value_objects/evaluation.hpp"

// The callable of a constant, `true` or `false`: takes nothing and gives its bit.
struct boolean_constant_callable {
    boolean_constant_callable(bool value);
    bool operator()(record& owner, size_t& remaining_steps, const std::vector<bool>& arguments) const;
private:
    bool value_;
};

#endif
