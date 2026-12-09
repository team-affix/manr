#include "infrastructure/default_partial_callable.hpp"

#include "value_objects/function_value.hpp"

default_partial_callable::default_partial_callable(size_t captured_count)
    : captured_count_(captured_count) {}

std::any default_partial_callable::operator()(record&, size_t&, const std::any* arguments) const {
    function_value applied = std::any_cast<const function_value&>(arguments[0]);
    for (size_t captured = 1; captured <= captured_count_; ++captured)
        applied.captured.push_back(arguments[captured]);
    return std::any(std::move(applied));
}
