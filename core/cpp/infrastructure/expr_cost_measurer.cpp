#include "infrastructure/expr_cost_measurer.hpp"

size_t expr_cost_measurer::measure_cost(const expr* e) {
    const auto found = costs_.find(e);
    if (found != costs_.end())
        return found->second;
    size_t total = 1;
    for (const expr* arg : e->args)
        total += measure_cost(arg);
    costs_.emplace(e, total);
    return total;
}
