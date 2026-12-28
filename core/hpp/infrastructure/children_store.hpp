#ifndef CHILDREN_STORE_HPP
#define CHILDREN_STORE_HPP

#include <cstddef>
#include <cstdint>
#include <unordered_map>
#include <vector>

// The options of each node of a search tree the search has opened so far, in the order they were opened.
struct children_store {
    children_store();
    const std::vector<size_t>& get_children(uint64_t node) const;
    void add_child(uint64_t node, size_t option);
private:
    std::unordered_map<uint64_t, std::vector<size_t>> children_;
    std::vector<size_t> none_;
};

#endif
