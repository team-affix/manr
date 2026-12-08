#include "infrastructure/literal_callable.hpp"

#include <utility>

literal_callable::literal_callable(std::any value)
    : value_(std::move(value)) {}

std::any literal_callable::operator()(record&, size_t&, const std::any*) const {
    return value_;
}
