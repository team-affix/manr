#include "infrastructure/cut_index.hpp"

#include <utility>

cut_index::cut_index()
    : cuts_()
    , cut_count_(0) {}

std::vector<cut> cut_index::get_cuts(const std::vector<bool>& table) const {
    const map_t::const_iterator found = cuts_.find(table);
    if (found == cuts_.end()) return {};
    return found->second;
}

void cut_index::set_cuts(const std::vector<bool>& table, std::vector<cut> cuts) {
    const map_t::iterator found = cuts_.find(table);
    if (found != cuts_.end()) {
        cut_count_ -= found->second.size();
        cuts_.erase(found);
    }
    if (cuts.empty()) return;
    cut_count_ += cuts.size();
    cuts_.emplace(table, std::move(cuts));
}

size_t cut_index::get_cut_count() const {
    return cut_count_;
}

void cut_index::clear_cuts() {
    cuts_.clear();
    cut_count_ = 0;
}
