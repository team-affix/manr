#include "infrastructure/hole_finder.hpp"

#include <variant>

const expr::var* hole_finder::find_hole(const expr* e) const {
    const expr::var* hole = std::get_if<expr::var>(&e->content);
    if (hole != nullptr)
        return hole;
    for (const expr* arg : std::get<expr::functor>(e->content).args) {
        const expr::var* found = find_hole(arg);
        if (found != nullptr)
            return found;
    }
    return nullptr;
}
