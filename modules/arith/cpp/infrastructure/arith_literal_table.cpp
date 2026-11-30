#include "infrastructure/arith_literal_table.hpp"

#include <variant>

arith_literal_table::arith_literal_table()
    : values_() {}

void arith_literal_table::insert(uint32_t symbol, const integer& value) {
    values_.emplace(symbol, value);
}

std::optional<integer> arith_literal_table::find_value(const expr* e) const {
    const expr::functor* functor = std::get_if<expr::functor>(&e->content);
    if (functor == nullptr || !functor->args.empty())
        return std::nullopt;
    const auto found = values_.find(functor->id);
    if (found == values_.end())
        return std::nullopt;
    return found->second;
}
