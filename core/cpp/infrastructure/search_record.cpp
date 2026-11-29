#include "infrastructure/search_record.hpp"

search_record::search_record()
    : best_(nullptr)
    , best_cost_(0)
    , parents_()
    , steps_(0) {}

void search_record::set_best(const expr* e, size_t cost) {
    best_ = e;
    best_cost_ = cost;
}

const expr* search_record::best() const {
    return best_;
}

size_t search_record::best_cost() const {
    return best_cost_;
}

void search_record::set_parent(const expr* child, const expr* parent) {
    parents_.emplace(child, parent);
}

bool search_record::reached(const expr* e) const {
    return parents_.contains(e);
}

const expr* search_record::parent(const expr* e) const {
    return parents_.at(e);
}

void search_record::count_step() {
    ++steps_;
}

size_t search_record::steps() const {
    return steps_;
}
