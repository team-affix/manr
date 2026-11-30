#include "infrastructure/expr_pool.hpp"

#include <utility>

const expr* expr_pool::make_functor(uint32_t id, const std::vector<const expr*>& args) {
    return intern(expr{.content = expr::functor{.id = id, .args = args}});
}

const expr* expr_pool::make_var(uint32_t index) {
    return intern(expr{.content = expr::var{.index = index}});
}

size_t expr_pool::size() const {
    return exprs_.size();
}

const expr* expr_pool::intern(expr&& e) {
    return &*exprs_.insert(std::move(e)).first;
}
