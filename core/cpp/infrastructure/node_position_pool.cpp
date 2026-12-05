#include "infrastructure/node_position_pool.hpp"

#include <functional>
#include <utility>
#include "debug_assert.hpp"

node_position_pool::node_position_pool()
    : positions_() {}

std::shared_ptr<const node_position> node_position_pool::make_node_position(
    const std::shared_ptr<const node_position>& parent, size_t child_index) {
    return intern(node_position{.parent = parent, .child_index = child_index});
}

size_t node_position_pool::size() const {
    return positions_.size();
}

std::shared_ptr<const node_position> node_position_pool::intern(node_position made) {
    const auto [entry, inserted] = positions_.try_emplace(key{.parent = made.parent.get(),
                                                              .child_index = made.child_index});
    if (!inserted) {
        const std::shared_ptr<const node_position> existing = entry->second.lock();
        DEBUG_ASSERT(existing != nullptr);
        return existing;
    }
    const std::shared_ptr<const node_position> interned(new node_position(std::move(made)), releaser{.pool_ = *this});
    entry->second = interned;
    return interned;
}

size_t node_position_pool::key_hasher::operator()(const key& k) const noexcept {
    static constexpr size_t k_odd_multiplier = 0x9e3779b97f4a7c15ULL;
    return std::hash<const node_position*>{}(k.parent) ^ (k.child_index * k_odd_multiplier);
}

void node_position_pool::releaser::operator()(const node_position* released) const {
    const size_t erased = pool_.positions_.erase(key{.parent = released->parent.get(),
                                                     .child_index = released->child_index});
    DEBUG_ASSERT(erased == 1);
    delete released;
}
