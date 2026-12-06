#ifndef FUNCTION_DEFINITION_HPP
#define FUNCTION_DEFINITION_HPP

#include <any>
#include <cstddef>
#include <functional>
#include <string>
#include "value_objects/type.hpp"

struct record;

// What a call or a reference names: the name it prints as, its function type, and how it runs. Every definition runs
// the same way, by its callable, whether it is a primitive or a body. The callable is handed the record being computed
// (`owner`, where the invocations it makes are kept), the steps the data row has left, and the argument values, one per
// parameter of the type. A definition never changes and its address is its identity, so it has no `operator<=>`.
struct function_definition {
    using callable_t = std::function<std::any(record& owner, size_t& remaining_steps, const std::any* arguments)>;

    std::string name;
    const type* function_type;
    callable_t callable;
};

#endif
