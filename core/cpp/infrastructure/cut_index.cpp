#include "infrastructure/cut_index.hpp"

#include <utility>

cut_index::cut_index()
    : cuts_()
    , none_() {}

const std::deque<wired_cut>& cut_index::get_cuts(size_t input_count) const {
    const map_t::const_iterator found = cuts_.find(input_count);
    if (found == cuts_.end()) return none_;
    return found->second;
}

void cut_index::set_cuts(size_t input_count, std::deque<wired_cut> cuts) {
    if (cuts.empty()) {
        cuts_.erase(input_count);
        return;
    }
    cuts_.insert_or_assign(input_count, std::move(cuts));
}

void cut_index::clear() {
    cuts_.clear();
}
