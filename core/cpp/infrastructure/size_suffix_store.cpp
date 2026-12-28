#include "infrastructure/size_suffix_store.hpp"
#include <algorithm>
#include "debug_assert.hpp"


size_suffix_store::size_suffix_store()
    : sizes_()
    , marks_() {}

void size_suffix_store::add_size(size_t size) {
    sizes_.push_back(size);
}

void size_suffix_store::mark_node(uint64_t node) {
    marks_[node] = sizes_.size();
}

double size_suffix_store::get_value_delta(uint64_t node) const {
    DEBUG_ASSERT(!sizes_.empty());
    const std::unordered_map<uint64_t, size_t>::const_iterator found = marks_.find(node);
    const size_t from = found == marks_.end() ? 0 : std::min(found->second, sizes_.size() - 1);
    return -static_cast<double>(*std::min_element(sizes_.begin() + static_cast<long>(from), sizes_.end()));
}

double size_suffix_store::value() const {
    DEBUG_ASSERT(!sizes_.empty());
    return -static_cast<double>(*std::min_element(sizes_.begin(), sizes_.end()));
}

void size_suffix_store::clear() {
    sizes_.clear();
    marks_.clear();
}
