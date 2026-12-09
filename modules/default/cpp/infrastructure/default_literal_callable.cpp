#include "infrastructure/default_literal_callable.hpp"

#include <utility>

default_literal_callable::default_literal_callable(std::any value)
    : value_(std::move(value)) {}

std::any default_literal_callable::operator()(record&, size_t&, const std::any*) const {
    return value_;
}
