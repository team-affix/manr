#include "infrastructure/equality_table.hpp"

#include <utility>
#include "debug_assert.hpp"

equality_table::equality_table()
    : equalities_() {}

void equality_table::insert(std::type_index key, type_equality equality) {
    [[maybe_unused]] const bool inserted = equalities_.emplace(key, std::move(equality)).second;
    DEBUG_ASSERT(inserted);
}

const type_equality& equality_table::get(std::type_index key) const {
    return equalities_.at(key);
}
