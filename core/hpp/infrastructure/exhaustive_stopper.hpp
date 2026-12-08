#ifndef EXHAUSTIVE_STOPPER_HPP
#define EXHAUSTIVE_STOPPER_HPP

// The best-improvement strategy: the search weighs every cut and every candidate before it takes a step.
struct exhaustive_stopper {
    bool stop_search() const;
};

#endif
