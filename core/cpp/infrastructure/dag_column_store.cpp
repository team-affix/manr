#include "infrastructure/dag_column_store.hpp"
#include "debug_assert.hpp"

dag_column_store::dag_column_store()
    : keyed_(nullptr)
    , nodes_()
    , hashes_()
    , none_() {}

const expression* dag_column_store::get_keyed() const {
    return keyed_;
}

void dag_column_store::set_keyed(const expression* keyed) {
    keyed_ = keyed;
}

const std::unordered_set<node_id>& dag_column_store::get_nodes(size_t hash) const {
    const auto found = nodes_.find(hash);
    return found == nodes_.end() ? none_ : found->second;
}

void dag_column_store::insert_column(node_id id, size_t hash) {
    const bool inserted = hashes_.emplace(id, hash).second;
    DEBUG_ASSERT(inserted);
    nodes_[hash].insert(id);
}

// A hash left with no node is forgotten.
void dag_column_store::erase_column(node_id id) {
    const size_t hash = hashes_.at(id);
    hashes_.erase(id);
    std::unordered_set<node_id>& keyed = nodes_.at(hash);
    keyed.erase(id);
    if (keyed.empty()) nodes_.erase(hash);
}

size_t dag_column_store::get_column_count() const {
    return hashes_.size();
}

void dag_column_store::clear() {
    keyed_ = nullptr;
    nodes_.clear();
    hashes_.clear();
}
