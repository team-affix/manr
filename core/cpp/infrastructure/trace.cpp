#include "infrastructure/trace.hpp"

#include <utility>
#include "debug_assert.hpp"

trace::trace()
    : budget_(0)
    , records_()
    , steps_() {}

size_t trace::get_budget() const {
    return budget_;
}

void trace::set_budget(size_t budget) {
    budget_ = budget;
}

std::vector<record>& trace::get_records() {
    return records_;
}

void trace::set_records(std::vector<record> records, std::vector<size_t> steps) {
    DEBUG_ASSERT(records.size() == steps.size());
    records_ = std::move(records);
    steps_ = std::move(steps);
}

size_t trace::get_steps(const record& root) const {
    const size_t index = static_cast<size_t>(&root - records_.data());
    DEBUG_ASSERT(index < steps_.size());
    return steps_[index];
}

void trace::set_steps(const record& root, size_t steps) {
    const size_t index = static_cast<size_t>(&root - records_.data());
    DEBUG_ASSERT(index < steps_.size());
    steps_[index] = steps;
}
