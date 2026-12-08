#include "infrastructure/candidate_table.hpp"

#include <utility>

candidate_table::candidate_table()
    : candidates_() {}

const candidate_table::candidates_t* candidate_table::find(const std::string& key) const {
    const auto found = candidates_.find(key);
    return found == candidates_.end() ? nullptr : &found->second;
}

void candidate_table::insert(std::string key, candidates_t candidates) {
    candidates_.insert_or_assign(std::move(key), std::move(candidates));
}
