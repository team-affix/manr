#ifndef FUNCTION_DEFINITION_HPP
#define FUNCTION_DEFINITION_HPP

#include <cstddef>
#include <functional>
#include <memory>
#include <string>
#include <vector>
#include "value_objects/bit_column.hpp"
#include "value_objects/columns.hpp"

struct expression;
struct record;

// What a call names: the name it prints as, how many bits it takes, how it runs, and, unless it is a primitive, the
// expression it is defined by (null for a primitive). Every definition runs the same way, by its callable, which is
// handed the record being computed (`owner`, where the steps are charged and the evaluations made are kept), the
// steps each row of the trace record has left, and the argument bits of every row, one column per parameter. It runs
// on all the rows at once and returns one bit per row, packed: an expression's first root. Its address is its identity, so it
// has no `operator<=>`.
struct function_definition {
    using callable_t =
        std::function<bit_column(record& owner, size_t& remaining_steps, const columns& arguments)>;

    std::string name;
    size_t parameter_count;
    callable_t callable;
    std::shared_ptr<::expression> expression;
};

#endif
