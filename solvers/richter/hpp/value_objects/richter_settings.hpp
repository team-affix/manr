#ifndef RICHTER_SETTINGS_HPP
#define RICHTER_SETTINGS_HPP

#include <compare>
#include <cstddef>
#include <cstdint>

// Every knob of a Richter search: the seed of its chances; how often, in thousandths, it applies a law instead of
// replacing a cut, and how often such a law grows; how often, in thousandths, it makes a helper move instead; how
// strongly a replacement is chosen for being small (the temperature: a candidate `n` nodes larger than another is e^(n
// / temperature) times less likely); how many trees the enumerator may try, how large, and how many fits it may
// propose; how many wirings the helper synthesizer may try; how many random trees the random synthesizer may try, and
// how many children, in thousandths, a node of one brings in on average; and how a random cut is made: the largest
// subtree size a root's chance grows with, the chance, in thousandths, that a node it takes in brings its whole
// subtree, else that it stops there, and else how many children, in thousandths, it takes on average whatever its
// width ((1000 - stop) * mean must stay under a million, so cuts stay small), and how many levels deep it may grow
// child by child; and the steps one sample may spend, the budget the start model is traced under.
struct richter_settings {
    uint64_t seed;
    size_t law_permille;
    size_t growing_law_permille;
    size_t helper_permille;
    double temperature;
    size_t max_enumerated;
    size_t max_enumerated_size;
    size_t max_fits;
    size_t max_wirings;
    size_t random_terms;
    size_t random_term_children_permille;
    size_t cut_max_root_weight;
    size_t cut_whole_subtree_permille;
    size_t cut_stop_permille;
    size_t cut_child_mean_permille;
    size_t cut_max_depth;
    size_t budget;
    auto operator<=>(const richter_settings&) const = default;
};

#endif
