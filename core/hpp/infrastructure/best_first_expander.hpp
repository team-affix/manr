#ifndef BEST_FIRST_EXPANDER_HPP
#define BEST_FIRST_EXPANDER_HPP

#include <cstddef>
#include <cstdint>
#include <iterator>
#include <map>
#include <vector>
#include "value_objects/expr.hpp"
#include "value_objects/frontier_entry.hpp"
#include "value_objects/rewrite.hpp"
#include "debug_assert.hpp"

// Best-first search over expressions. The frontier holds reached expressions not yet expanded, keyed by their own
// cost. Each `expand()` expands the cheapest: detects its rewrites (the expensive part) and performs all of them, so
// every result is costed before anything is ordered by it. A result reached before (expressions are interned) is not
// queued again. When the frontier exceeds its capacity, the most expensive expression is evicted. The cheapest
// expression ever reached, each reached expression's parent and every performed rewrite (a step) are recorded.
//
// Detection happens only for expanded expressions; performing is the certain, cheap remainder. Ordering by the
// source's cost instead (performing one rewrite per step) lets a cheap result's descendants starve its siblings.
template<typename IDetect, typename IMeasureCost, typename IBestCost, typename ISetBest, typename IReached,
         typename ISetParent, typename ICountStep>
struct best_first_expander {
    best_first_expander(IDetect& detect,
                        IMeasureCost& measure_cost,
                        IBestCost& best_cost,
                        ISetBest& set_best,
                        IReached& reached,
                        ISetParent& set_parent,
                        ICountStep& count_step,
                        const expr* initial,
                        size_t frontier_capacity);
    bool expand();
private:
    IDetect& detect_;
    IMeasureCost& measure_cost_;
    IBestCost& best_cost_;
    ISetBest& set_best_;
    IReached& reached_;
    ISetParent& set_parent_;
    ICountStep& count_step_;
    size_t frontier_capacity_;
    std::map<frontier_entry, const expr*> frontier_;
    std::vector<rewrite> detected_;
    uint64_t enqueued_;
};

#define BEST_FIRST_EXPANDER_TEMPLATE                                                                              \
    template<typename IDetect, typename IMeasureCost, typename IBestCost, typename ISetBest, typename IReached,    \
             typename ISetParent, typename ICountStep>
#define BEST_FIRST_EXPANDER \
    best_first_expander<IDetect, IMeasureCost, IBestCost, ISetBest, IReached, ISetParent, ICountStep>

BEST_FIRST_EXPANDER_TEMPLATE BEST_FIRST_EXPANDER::best_first_expander(
    IDetect& detect,
    IMeasureCost& measure_cost,
    IBestCost& best_cost,
    ISetBest& set_best,
    IReached& reached,
    ISetParent& set_parent,
    ICountStep& count_step,
    const expr* initial,
    size_t frontier_capacity)
    : detect_(detect)
    , measure_cost_(measure_cost)
    , best_cost_(best_cost)
    , set_best_(set_best)
    , reached_(reached)
    , set_parent_(set_parent)
    , count_step_(count_step)
    , frontier_capacity_(frontier_capacity)
    , frontier_{{frontier_entry{.cost = measure_cost.measure_cost(initial), .order = 0}, initial}}
    , detected_()
    , enqueued_(1) {
    set_parent_.set_parent(initial, nullptr);
    set_best_.set_best(initial, measure_cost_.measure_cost(initial));
}

BEST_FIRST_EXPANDER_TEMPLATE bool BEST_FIRST_EXPANDER::expand() {
    if (frontier_.empty())
        return false;
    const expr* expanded = frontier_.begin()->second;
    frontier_.erase(frontier_.begin());
    detected_.clear();
    detect_.detect(expanded, detected_);
    for (const rewrite& detected : detected_) {
        count_step_.count_step();
        const expr* result = detected();
        DEBUG_ASSERT(result != nullptr);
        if (reached_.reached(result))
            continue;
        set_parent_.set_parent(result, expanded);
        const size_t cost = measure_cost_.measure_cost(result);
        if (cost < best_cost_.best_cost())
            set_best_.set_best(result, cost);
        frontier_.emplace(frontier_entry{.cost = cost, .order = enqueued_++}, result);
        if (frontier_.size() > frontier_capacity_)
            frontier_.erase(std::prev(frontier_.end()));
    }
    return true;
}

#undef BEST_FIRST_EXPANDER
#undef BEST_FIRST_EXPANDER_TEMPLATE

#endif
