#include "infrastructure/expr_cost_measurer.hpp"

#include <variant>

size_t expr_cost_measurer::measure_cost(const expr* e) {
    const auto found = costs_.find(e);
    if (found != costs_.end())
        return found->second;
    const expr::functor* functor = std::get_if<expr::functor>(&e->content);
    const size_t arity = functor == nullptr ? 0 : functor->args.size();
    size_t total = 1;
    for (size_t position = 0; position < arity; ++position)
        total += measure_cost(functor->args[position]);
    costs_.emplace(e, total);
    return total;
}
