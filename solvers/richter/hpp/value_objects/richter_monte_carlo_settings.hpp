#ifndef RICHTER_MONTE_CARLO_SETTINGS_HPP
#define RICHTER_MONTE_CARLO_SETTINGS_HPP

#include <cstddef>
#include <cstdint>

// Every knob of the tree search that chooses Aki's moves: the seed of its rollouts, how far ucb1 explores, how much a
// node is worth its best episode rather than its mean (mixmax), how many options a node opens with its visits
// (constant * visits^exponent), and how many visits a node at the frontier takes before the search commits to its
// best child.
struct richter_monte_carlo_settings {
    uint64_t seed;
    double exploration_constant;
    double best_weight;
    double widening_constant;
    double widening_exponent;
    size_t commit_visits;
    auto operator<=>(const richter_monte_carlo_settings&) const = default;
};

#endif
