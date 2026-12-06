#include "infrastructure/data_row_store.hpp"

#include <utility>
#include "debug_assert.hpp"

data_row_store::data_row_store()
    : step_budget_(0)
    , rows_() {}

size_t data_row_store::get_step_budget() const {
    return step_budget_;
}

void data_row_store::set_step_budget(size_t step_budget) {
    step_budget_ = step_budget;
}

void data_row_store::insert_data_row(std::unique_ptr<invocation, invocation_releaser> root, size_t steps) {
    const invocation* const key = root.get();
    [[maybe_unused]] const bool inserted = rows_.emplace(key, data_row{.root = std::move(root), .steps = steps}).second;
    DEBUG_ASSERT(inserted);
}

size_t data_row_store::get_steps(const invocation* root) const {
    return rows_.at(root).steps;
}

void data_row_store::set_steps(const invocation* root, size_t steps) {
    rows_.at(root).steps = steps;
}
