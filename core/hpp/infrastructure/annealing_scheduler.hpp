#ifndef ANNEALING_SCHEDULER_HPP
#define ANNEALING_SCHEDULER_HPP

#include <cmath>
#include <cstddef>
#include "debug_assert.hpp"

// Sets how freely the search moves at a given move, in cycles: each cycle holds the temperature and the growing laws'
// share at their peak for its hot moves, so the model is shaken out of where it sits, then lowers both in a straight
// line to their cold values over its cooling moves, so it settles again. Each cycle's peak lies nearer the cold values
// than the last: the part above them keeps the decay (in thousandths) of what it was, so the kicks shrink.
template<typename ISetTemperature, typename ISetGrowingPermille>
struct annealing_scheduler {
    annealing_scheduler(ISetTemperature& set_temperature, ISetGrowingPermille& set_growing_permille,
                        double cold_temperature, double hot_temperature, size_t cold_growing_permille,
                        size_t hot_growing_permille, size_t hot_moves, size_t cooling_moves, size_t decay_permille);
    void schedule(size_t move);
private:
    ISetTemperature& set_temperature_;
    ISetGrowingPermille& set_growing_permille_;
    double cold_temperature_;
    double hot_temperature_;
    size_t cold_growing_permille_;
    size_t hot_growing_permille_;
    size_t hot_moves_;
    size_t cooling_moves_;
    size_t decay_permille_;
};

#define ANNEALING_SCHEDULER_TEMPLATE template<typename ISetTemperature, typename ISetGrowingPermille>
#define ANNEALING_SCHEDULER annealing_scheduler<ISetTemperature, ISetGrowingPermille>

ANNEALING_SCHEDULER_TEMPLATE
ANNEALING_SCHEDULER::annealing_scheduler(ISetTemperature& set_temperature, ISetGrowingPermille& set_growing_permille,
                                         double cold_temperature, double hot_temperature,
                                         size_t cold_growing_permille, size_t hot_growing_permille,
                                         size_t hot_moves, size_t cooling_moves, size_t decay_permille)
    : set_temperature_(set_temperature)
    , set_growing_permille_(set_growing_permille)
    , cold_temperature_(cold_temperature)
    , hot_temperature_(hot_temperature)
    , cold_growing_permille_(cold_growing_permille)
    , hot_growing_permille_(hot_growing_permille)
    , hot_moves_(hot_moves)
    , cooling_moves_(cooling_moves)
    , decay_permille_(decay_permille) {}

ANNEALING_SCHEDULER_TEMPLATE
void ANNEALING_SCHEDULER::schedule(size_t move) {
    DEBUG_ASSERT(cooling_moves_ > 0 && decay_permille_ <= 1000);
    DEBUG_ASSERT(hot_temperature_ >= cold_temperature_ && hot_growing_permille_ >= cold_growing_permille_);
    const size_t cycle_moves = hot_moves_ + cooling_moves_;
    const size_t cycle = move / cycle_moves;
    const size_t place = move % cycle_moves;
    // How much of the peak's lift above cold is left this cycle, and how much of that this move keeps.
    const double peak = std::pow(static_cast<double>(decay_permille_) / 1000.0, static_cast<double>(cycle));
    const bool hot = place < hot_moves_;
    const double cooled = hot ? 0.0 : static_cast<double>(place - hot_moves_) / static_cast<double>(cooling_moves_);
    const double lift = peak * (1.0 - cooled);
    set_temperature_.set_temperature(cold_temperature_ + (hot_temperature_ - cold_temperature_) * lift);
    const double growing_lift = static_cast<double>(hot_growing_permille_ - cold_growing_permille_) * lift;
    set_growing_permille_.set_growing_permille(cold_growing_permille_ + static_cast<size_t>(std::lround(growing_lift)));
}

#undef ANNEALING_SCHEDULER_TEMPLATE
#undef ANNEALING_SCHEDULER

#endif
