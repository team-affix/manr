#include "infrastructure/abs_index_table.hpp"

#include <variant>

abs_index_table::abs_index_table()
    : symbols_()
    , indices_() {}

size_t abs_index_table::size() const {
    return symbols_.size();
}

uint32_t abs_index_table::get_symbol(size_t index) const {
    return symbols_[index];
}

void abs_index_table::insert(uint32_t symbol) {
    indices_.emplace(symbol, symbols_.size());
    symbols_.push_back(symbol);
}

std::optional<size_t> abs_index_table::find_index(const expr* e) const {
    const expr::functor* functor = std::get_if<expr::functor>(&e->content);
    if (functor == nullptr || !functor->args.empty())
        return std::nullopt;
    const auto found = indices_.find(functor->id);
    if (found == indices_.end())
        return std::nullopt;
    return found->second;
}
