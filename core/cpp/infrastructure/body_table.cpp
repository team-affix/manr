#include "infrastructure/body_table.hpp"

#include "debug_assert.hpp"

body_table::body_table()
    : bodies_() {}

void body_table::insert(const function_definition* definition, body* syntax) {
    [[maybe_unused]] const bool inserted = bodies_.emplace(definition, syntax).second;
    DEBUG_ASSERT(inserted);
}

body* body_table::get(const function_definition* definition) const {
    const auto found = bodies_.find(definition);
    return found == bodies_.end() ? nullptr : found->second;
}

void body_table::erase(const function_definition* definition) {
    bodies_.erase(definition);
}
