#include "infrastructure/default_term_bank_table.hpp"

#include <utility>

default_term_bank_table::default_term_bank_table(size_t max_banked_terms)
    : banks_()
    , used_()
    , banked_terms_(0)
    , max_banked_terms_(max_banked_terms) {}

default_term_bank_table::terms_t default_term_bank_table::find(const std::string& key) {
    const auto found = banks_.find(key);
    if (found == banks_.end()) return nullptr;
    used_.splice(used_.end(), used_, found->second.second);
    return found->second.first;
}

void default_term_bank_table::insert(std::string key, terms_t terms) {
    if (terms->size() > max_banked_terms_ || banks_.contains(key)) return;
    banked_terms_ += terms->size();
    while (banked_terms_ > max_banked_terms_) {
        const auto dropped = banks_.find(used_.front());
        banked_terms_ -= dropped->second.first->size();
        banks_.erase(dropped);
        used_.pop_front();
    }
    const list_t::iterator used = used_.insert(used_.end(), key);
    banks_.emplace(std::move(key), std::make_pair(std::move(terms), used));
}
