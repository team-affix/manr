#include "infrastructure/term_bank_table.hpp"

#include <utility>

term_bank_table::term_bank_table()
    : banks_() {}

const term_bank_table::terms_t* term_bank_table::find(const std::string& key) const {
    const auto found = banks_.find(key);
    return found == banks_.end() ? nullptr : &found->second;
}

const term_bank_table::terms_t& term_bank_table::insert(std::string key, terms_t terms) {
    return banks_.insert_or_assign(std::move(key), std::move(terms)).first->second;
}
