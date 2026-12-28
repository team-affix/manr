#ifndef NUMBER_MIXER_HPP
#define NUMBER_MIXER_HPP

#include <cstdint>

// Mixes a number into one that looks random: every bit of it depends on every bit of the number, and the same number
// always mixes the same (SplitMix64's finalizer).
struct number_mixer {
    uint64_t mix_number(uint64_t number) const;
};

#endif
