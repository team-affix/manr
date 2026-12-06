#include "infrastructure/data_row_store.hpp"

#include <utility>
#include "debug_assert.hpp"

data_row_store::data_row_store()
    : rows_() {}

void data_row_store::insert_data_row(std::unique_ptr<invocation, invocation_releaser> root, size_t slack) {
    const invocation* const key = root.get();
    [[maybe_unused]] const bool inserted = rows_.emplace(key, data_row{.root = std::move(root), .slack = slack}).second;
    DEBUG_ASSERT(inserted);
}

size_t data_row_store::get_slack(const invocation* root) const {
    return rows_.at(root).slack;
}

void data_row_store::set_slack(const invocation* root, size_t slack) {
    rows_.at(root).slack = slack;
}
