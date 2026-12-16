#ifndef ANNEALING_STORE_HPP
#define ANNEALING_STORE_HPP

#include <cstddef>

// Holds how freely the search moves now: the temperature cut replacement chooses with, and how often, in thousandths,
// a law it applies is a growing one. A schedule may change them between moves; nothing else does.
struct annealing_store {
    annealing_store(double temperature, size_t growing_permille);
    double get_temperature() const;
    void set_temperature(double temperature);
    size_t get_growing_permille() const;
    void set_growing_permille(size_t growing_permille);
private:
    double temperature_;
    size_t growing_permille_;
};

#endif
