#ifndef DEFAULT_LITERAL_CALLABLE_HPP
#define DEFAULT_LITERAL_CALLABLE_HPP

#include <any>
#include <cstddef>
#include "value_objects/evaluation.hpp"

// The callable of a literal: returns the value it holds, whatever it is handed.
struct default_literal_callable {
    default_literal_callable(std::any value);
    std::any operator()(record& owner, size_t& remaining_steps, const std::any* arguments) const;
private:
    std::any value_;
};

#endif
