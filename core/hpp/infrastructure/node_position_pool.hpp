#ifndef NODE_POSITION_POOL_HPP
#define NODE_POSITION_POOL_HPP

#include <cstddef>
#include <memory>
#include <unordered_map>
#include "value_objects/node_position.hpp"

// Interns positions: a parent (null for the body's root) and a child index give one position, shared by everyone who
// asks for it. Unlike nodes, positions rely on this: equal positions are one object, so they compare and hash by
// address. The pool holds no position alive; when the last holder lets go, the position leaves the pool. The pool
// must outlive its positions.
struct node_position_pool {
    node_position_pool();
    std::shared_ptr<const node_position> make_node_position(const std::shared_ptr<const node_position>& parent,
                                                            size_t child_index);
    size_t size() const;
private:
    struct key {
        const node_position* parent;
        size_t child_index;
        auto operator<=>(const key&) const = default;
    };
    struct key_hasher {
        size_t operator()(const key& k) const noexcept;
    };
    // The deleter of every position the pool makes: removes its entry, then frees it.
    struct releaser {
        node_position_pool& pool_;
        void operator()(const node_position* released) const;
    };
    using map_t = std::unordered_map<key, std::weak_ptr<const node_position>, key_hasher>;

    std::shared_ptr<const node_position> intern(node_position made);

    map_t positions_;
};

#endif
