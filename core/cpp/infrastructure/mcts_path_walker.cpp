#include "infrastructure/mcts_path_walker.hpp"

// splitmix64 over the parent's name mixed with the choice.
uint64_t mcts_path_walker::walk(const uint64_t& node, const size_t& choice) const {
    uint64_t mixed = node ^ (static_cast<uint64_t>(choice) + k_golden_ratio + (node << k_combine_left_shift)
                             + (node >> k_combine_right_shift));
    mixed = (mixed ^ (mixed >> k_first_shift)) * k_first_multiplier;
    mixed = (mixed ^ (mixed >> k_second_shift)) * k_second_multiplier;
    return mixed ^ (mixed >> k_final_shift);
}
