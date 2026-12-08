#ifndef EAGER_STOPPER_HPP
#define EAGER_STOPPER_HPP

// The first-improvement strategy: the search takes the first step that saves anything.
struct eager_stopper {
    bool stop_search() const;
};

#endif
