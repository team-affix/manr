#include "infrastructure/hole_collector.hpp"

#include <variant>

void hole_collector::collect_holes(const expr* e, std::set<uint32_t>& holes) const {
    const expr::var* hole = std::get_if<expr::var>(&e->content);
    if (hole != nullptr) {
        holes.insert(hole->index);
        return;
    }
    for (const expr* arg : std::get<expr::functor>(e->content).args)
        collect_holes(arg, holes);
}
