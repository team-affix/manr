#ifndef MCTS_PATH_WALKER_HPP
#define MCTS_PATH_WALKER_HPP

#include <cstddef>
#include <cstdint>

// Names an MCTS node by the path of choices from the root, hashed into 64 bits. A choice is the index of a detected
// rewrite; detection order is deterministic, so the same index from the same node is the same rewrite. Two routes
// to the same expression are different nodes, so this is tree MCTS. The root is node 0.
struct mcts_path_walker {
    uint64_t walk(const uint64_t& node, const size_t& choice) const;
private:
    static constexpr uint64_t k_golden_ratio = 0x9e3779b97f4a7c15ull;
    static constexpr uint64_t k_first_multiplier = 0xbf58476d1ce4e5b9ull;
    static constexpr uint64_t k_second_multiplier = 0x94d049bb133111ebull;
    static constexpr unsigned k_combine_left_shift = 6;
    static constexpr unsigned k_combine_right_shift = 2;
    static constexpr unsigned k_first_shift = 30;
    static constexpr unsigned k_second_shift = 27;
    static constexpr unsigned k_final_shift = 31;
};

#endif
