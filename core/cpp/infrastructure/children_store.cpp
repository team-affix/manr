#include "infrastructure/children_store.hpp"


children_store::children_store()
    : children_()
    , none_() {}

const std::vector<size_t>& children_store::get_children(uint64_t node) const {
    const std::unordered_map<uint64_t, std::vector<size_t>>::const_iterator found = children_.find(node);
    if (found == children_.end()) return none_;
    return found->second;
}

void children_store::add_child(uint64_t node, size_t option) {
    children_[node].push_back(option);
}
