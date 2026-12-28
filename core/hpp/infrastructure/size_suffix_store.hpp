#ifndef SIZE_SUFFIX_STORE_HPP
#define SIZE_SUFFIX_STORE_HPP

#include <cstddef>
#include <cstdint>
#include <unordered_map>
#include <vector>

// The sizes of the model an episode has held, in order, and where in them each node of the search tree the episode
// passed was reached: before the next size, the one the move under way leads to. A node's reward is the smallest size
// from there to the end of the episode, negated, so a smaller model is a higher reward: what the episode found below
// the node, and only that. A node not marked in the episode, the root, was reached at the first size. The episode's
// reward is the root's.
struct size_suffix_store {
    size_suffix_store();
    void add_size(size_t size);
    void mark_node(uint64_t node);
    double get_value_delta(uint64_t node) const;
    double value() const;
    void clear();
private:
    std::vector<size_t> sizes_;
    std::unordered_map<uint64_t, size_t> marks_;
};

#endif
