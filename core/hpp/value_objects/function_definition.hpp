#ifndef FUNCTION_DEFINITION_HPP
#define FUNCTION_DEFINITION_HPP

#include <cstddef>
#include <functional>
#include <memory>
#include <string>
#include <vector>

struct expression;
struct record;

// What a call names: the name it prints as, how many bits it takes, how it runs, and, unless it is a primitive, the
// expression it is defined by (null for a primitive). Every definition runs the same way, by its callable, which is
// handed the record being computed (`owner`, where the steps are charged and the evaluations made are kept), the
// steps the trace record has left, and the argument bits, one per parameter. It returns one bit: an expression's
// first root. Its address is its identity, so it has no `operator<=>`.
struct function_definition {
    using callable_t =
        std::function<bool(record& owner, size_t& remaining_steps, const std::vector<bool>& arguments)>;

    std::string name;
    size_t parameter_count;
    callable_t callable;
    std::shared_ptr<::expression> expression;
};

#endif
