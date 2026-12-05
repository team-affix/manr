#include "infrastructure/position_pool.hpp"

#include <functional>
#include <utility>
#include "debug_assert.hpp"

position_pool::position_pool()
    : positions_() {}

std::shared_ptr<const position> position_pool::make_position(const std::shared_ptr<const position>& parent,
                                                          size_t child_index) {
    return intern(position{.parent = parent, .child_index = child_index});
}

size_t position_pool::size() const {
    return positions_.size();
}

std::shared_ptr<const position> position_pool::intern(position made) {
    const auto [entry, inserted] = positions_.try_emplace(key{.parent = made.parent.get(),
                                                              .child_index = made.child_index});
    if (!inserted) {
        const std::shared_ptr<const position> existing = entry->second.lock();
        DEBUG_ASSERT(existing != nullptr);
        return existing;
    }
    const std::shared_ptr<const position> interned(new position(std::move(made)), releaser{.pool_ = *this});
    entry->second = interned;
    return interned;
}

size_t position_pool::key_hasher::operator()(const key& k) const noexcept {
    static constexpr size_t k_odd_multiplier = 0x9e3779b97f4a7c15ULL;
    return std::hash<const position*>{}(k.parent) ^ (k.child_index * k_odd_multiplier);
}

void position_pool::releaser::operator()(const position* released) const {
    const size_t erased = pool_.positions_.erase(key{.parent = released->parent.get(),
                                                     .child_index = released->child_index});
    DEBUG_ASSERT(erased == 1);
    delete released;
}
