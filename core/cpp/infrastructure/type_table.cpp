#include "infrastructure/type_table.hpp"
#include "debug_assert.hpp"

type_table::type_table()
    : types_() {}

void type_table::insert(std::type_index key, type descriptor) {
    const bool inserted = types_.emplace(key, std::move(descriptor)).second;
    DEBUG_ASSERT(inserted);
}

const type& type_table::get(std::type_index key) const {
    return types_.at(key);
}
