#include "infrastructure/annealing_store.hpp"

#include "debug_assert.hpp"

annealing_store::annealing_store(double temperature, size_t growing_permille)
    : temperature_(temperature)
    , growing_permille_(growing_permille) {}

double annealing_store::get_temperature() const {
    return temperature_;
}

void annealing_store::set_temperature(double temperature) {
    DEBUG_ASSERT(temperature > 0);
    temperature_ = temperature;
}

size_t annealing_store::get_growing_permille() const {
    return growing_permille_;
}

void annealing_store::set_growing_permille(size_t growing_permille) {
    DEBUG_ASSERT(growing_permille <= 1000);
    growing_permille_ = growing_permille;
}
