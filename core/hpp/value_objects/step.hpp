#ifndef STEP_HPP
#define STEP_HPP

#include "value_objects/replacement.hpp"

// One move of the search: a fitted replacement and how many nodes writing it, then inlining its call, saves.
struct step {
    ::replacement replacement;
    long long gain;
};

#endif
