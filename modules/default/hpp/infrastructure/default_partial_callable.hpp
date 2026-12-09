#ifndef DEFAULT_PARTIAL_CALLABLE_HPP
#define DEFAULT_PARTIAL_CALLABLE_HPP

#include <any>
#include <cstddef>
#include "value_objects/evaluation.hpp"

// The callable of `partial`: partial(f, a1, ..., ak) is the function value f with a1 ... ak captured after what f has
// captured already, so applying it to the rest runs f on all of them. How many it captures is fixed when it is made.
struct default_partial_callable {
    default_partial_callable(size_t captured_count);
    std::any operator()(record& owner, size_t& remaining_steps, const std::any* arguments) const;
private:
    size_t captured_count_;
};

#endif
