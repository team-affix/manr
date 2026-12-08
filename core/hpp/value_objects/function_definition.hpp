#ifndef FUNCTION_DEFINITION_HPP
#define FUNCTION_DEFINITION_HPP

#include <any>
#include <cstddef>
#include <functional>
#include <memory>
#include <string>

struct expression;
struct record;
struct type;

// What a call or a reference names: the name it prints as, its function type, how it runs, and, unless it is a
// primitive, the expression it is defined by (null for a primitive). Every definition runs the same way, by its
// callable, which is handed the record being computed (`owner`, where the steps are charged and the evaluations made
// are kept), the steps the trace record has left, and the argument values, one per parameter of the type. Its address
// is its identity, so it has no `operator<=>`.
struct function_definition {
    using callable_t = std::function<std::any(record& owner, size_t& remaining_steps, const std::any* arguments)>;

    std::string name;
    const type* function_type;
    callable_t callable;
    std::shared_ptr<::expression> expression;
};

#endif
