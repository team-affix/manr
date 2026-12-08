#include "infrastructure/trace.hpp"

#include <utility>

trace::trace()
    : budget_(0)
    , records_() {}

size_t trace::get_budget() const {
    return budget_;
}

void trace::set_budget(size_t budget) {
    budget_ = budget;
}

std::vector<record>& trace::get_records() {
    return records_;
}

void trace::set_records(std::vector<record> records) {
    records_ = std::move(records);
}
