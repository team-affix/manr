#ifndef SIZE_COUNTER_HPP
#define SIZE_COUNTER_HPP

#include <cstddef>
#include <vector>
#include "value_objects/expression.hpp"

// Counts a model's size, the objective: the nodes of its expression and of every expression it reaches, each
// expression counted once however often it is reached.
template<typename IFindExpressions>
struct size_counter {
    size_counter(IFindExpressions& find_expressions);
    size_t count_size(expression& model) const;
private:
    IFindExpressions& find_expressions_;
};

#define SIZE_COUNTER_TEMPLATE template<typename IFindExpressions>
#define SIZE_COUNTER size_counter<IFindExpressions>

SIZE_COUNTER_TEMPLATE
SIZE_COUNTER::size_counter(IFindExpressions& find_expressions)
    : find_expressions_(find_expressions) {}

SIZE_COUNTER_TEMPLATE
size_t SIZE_COUNTER::count_size(expression& model) const {
    size_t size = 0;
    for (const expression* const counted : find_expressions_.find_expressions(model, {}))
        size += counted->nodes.size();
    return size;
}

#undef SIZE_COUNTER_TEMPLATE
#undef SIZE_COUNTER

#endif
