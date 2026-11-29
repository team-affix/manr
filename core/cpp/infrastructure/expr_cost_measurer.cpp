#include "infrastructure/expr_cost_measurer.hpp"
#include <variant>

size_t expr_cost_measurer::measure_cost(const expr* e) {
    const auto found = costs_.find(e);
    if (found != costs_.end())
        return found->second;
    size_t total = 1;
    if (const expr::functor* f = std::get_if<expr::functor>(&e->content))
        for (const expr* arg : f->args)
            total += measure_cost(arg);
    costs_.emplace(e, total);
    return total;
}
