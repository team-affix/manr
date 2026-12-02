#include "infrastructure/value_type_table.hpp"
#include "debug_assert.hpp"

value_type_table::value_type_table()
    : descriptors_() {}

void value_type_table::insert(std::type_index type, value_type descriptor) {
    const bool inserted = descriptors_.emplace(type, std::move(descriptor)).second;
    DEBUG_ASSERT(inserted);
}

const value_type& value_type_table::get(std::type_index type) const {
    return descriptors_.at(type);
}
