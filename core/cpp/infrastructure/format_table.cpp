#include "infrastructure/format_table.hpp"

#include <utility>
#include "debug_assert.hpp"

format_table::format_table()
    : formats_() {}

void format_table::insert(std::type_index key, type_format format) {
    [[maybe_unused]] const bool inserted = formats_.emplace(key, std::move(format)).second;
    DEBUG_ASSERT(inserted);
}

const type_format& format_table::get(std::type_index key) const {
    return formats_.at(key);
}
