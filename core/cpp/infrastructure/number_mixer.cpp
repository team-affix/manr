#include "infrastructure/number_mixer.hpp"


uint64_t number_mixer::mix_number(uint64_t number) const {
    uint64_t mixed = number + 0x9e3779b97f4a7c15ULL;
    mixed = (mixed ^ (mixed >> 30)) * 0xbf58476d1ce4e5b9ULL;
    mixed = (mixed ^ (mixed >> 27)) * 0x94d049bb133111ebULL;
    return mixed ^ (mixed >> 31);
}
