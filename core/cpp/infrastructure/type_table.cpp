#include "infrastructure/type_table.hpp"

#include <utility>
#include "debug_assert.hpp"

type_table::type_table()
    : descriptors_() {}

void type_table::insert(std::type_index key, type_descriptor descriptor) {
    [[maybe_unused]] const bool inserted = descriptors_.emplace(key, std::move(descriptor)).second;
    DEBUG_ASSERT(inserted);
}

const type_descriptor& type_table::get(std::type_index key) const {
    return descriptors_.at(key);
}
