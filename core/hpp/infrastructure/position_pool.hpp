#ifndef POSITION_POOL_HPP
#define POSITION_POOL_HPP

#include <cstddef>
#include <memory>
#include <unordered_map>
#include "value_objects/position.hpp"

// Interns positions: a parent (null for the body's root) and a child index give one position, shared by everyone who
// asks for it. Unlike nodes, positions rely on this: equal positions are one object, so they compare and hash by
// address. The pool holds no position alive; when the last holder lets go, the position leaves the pool. The pool
// must outlive its positions.
struct position_pool {
    position_pool();
    std::shared_ptr<const position> make_position(const std::shared_ptr<const position>& parent, size_t child_index);
    size_t size() const;
private:
    struct key {
        const position* parent;
        size_t child_index;
        auto operator<=>(const key&) const = default;
    };
    struct key_hasher {
        size_t operator()(const key& k) const noexcept;
    };
    // The deleter of every position the pool makes: removes its entry, then frees it.
    struct releaser {
        position_pool& pool_;
        void operator()(const position* released) const;
    };
    using map_t = std::unordered_map<key, std::weak_ptr<const position>, key_hasher>;

    std::shared_ptr<const position> intern(position made);

    map_t positions_;
};

#endif
