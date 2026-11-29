#ifndef MCTS_SIMULATOR_HPP
#define MCTS_SIMULATOR_HPP

#include <cstddef>
#include <vector>
#include "value_objects/expr.hpp"
#include "value_objects/rewrite.hpp"
#include "debug_assert.hpp"

// Monte Carlo tree search over rewrites, for reductions that only pay off several rewrites later.
//
// Each `simulate()` is one simulation from the initial expression: up to `probing_depth` steps. At each step the
// rewrites of the current expression are detected, the injected chooser picks one by index (UCT inside the tree,
// uniformly at random past its frontier), and only that one is performed. A simulation stops early at an expression
// with no rewrites. The simulation is rewarded by the smallest cost it reached anywhere along the way, not the
// cost it ended on, because any prefix of a derivation is itself a derivation:
//
//     reward = (initial cost - smallest cost reached) / initial cost
//
// so an expansion that leads to a big collapse within the probing depth is credited with the collapse.
// The cheapest expression any simulation reached, the expression each was first reached from and every simulation
// (a step) are recorded.
template<typename IDetect, typename IMeasureCost, typename IChoose, typename ISetValue, typename ITerminate,
         typename IBestCost, typename ISetBest, typename IReached, typename ISetParent, typename ICountStep,
         typename ISteps>
struct mcts_simulator {
    mcts_simulator(IDetect& detect,
                   IMeasureCost& measure_cost,
                   IChoose& choose,
                   ISetValue& set_value,
                   ITerminate& terminate,
                   IBestCost& best_cost,
                   ISetBest& set_best,
                   IReached& reached,
                   ISetParent& set_parent,
                   ICountStep& count_step,
                   ISteps& steps,
                   const expr* initial,
                   size_t probing_depth,
                   size_t max_simulations);
    bool simulate();
private:
    IDetect& detect_;
    IMeasureCost& measure_cost_;
    IChoose& choose_;
    ISetValue& set_value_;
    ITerminate& terminate_;
    IBestCost& best_cost_;
    ISetBest& set_best_;
    IReached& reached_;
    ISetParent& set_parent_;
    ICountStep& count_step_;
    ISteps& steps_;
    const expr* initial_;
    size_t initial_cost_;
    size_t probing_depth_;
    size_t max_simulations_;
    std::vector<rewrite> detected_;
    std::vector<size_t> choices_;
};

#define MCTS_SIMULATOR_TEMPLATE                                                                                   \
    template<typename IDetect, typename IMeasureCost, typename IChoose, typename ISetValue, typename ITerminate,  \
             typename IBestCost, typename ISetBest, typename IReached, typename ISetParent, typename ICountStep,  \
             typename ISteps>
#define MCTS_SIMULATOR                                                                                            \
    mcts_simulator<IDetect, IMeasureCost, IChoose, ISetValue, ITerminate, IBestCost, ISetBest, IReached,          \
                   ISetParent, ICountStep, ISteps>

MCTS_SIMULATOR_TEMPLATE MCTS_SIMULATOR::mcts_simulator(
    IDetect& detect,
    IMeasureCost& measure_cost,
    IChoose& choose,
    ISetValue& set_value,
    ITerminate& terminate,
    IBestCost& best_cost,
    ISetBest& set_best,
    IReached& reached,
    ISetParent& set_parent,
    ICountStep& count_step,
    ISteps& steps,
    const expr* initial,
    size_t probing_depth,
    size_t max_simulations)
    : detect_(detect)
    , measure_cost_(measure_cost)
    , choose_(choose)
    , set_value_(set_value)
    , terminate_(terminate)
    , best_cost_(best_cost)
    , set_best_(set_best)
    , reached_(reached)
    , set_parent_(set_parent)
    , count_step_(count_step)
    , steps_(steps)
    , initial_(initial)
    , initial_cost_(measure_cost.measure_cost(initial))
    , probing_depth_(probing_depth)
    , max_simulations_(max_simulations)
    , detected_()
    , choices_() {
    set_parent_.set_parent(initial_, nullptr);
    set_best_.set_best(initial_, initial_cost_);
}

MCTS_SIMULATOR_TEMPLATE bool MCTS_SIMULATOR::simulate() {
    if (steps_.steps() == max_simulations_)
        return false;
    const expr* current = initial_;
    size_t smallest_cost = initial_cost_;
    for (size_t step = 0; step < probing_depth_; ++step) {
        detected_.clear();
        detect_.detect(current, detected_);
        if (detected_.empty())
            break;
        choices_.resize(detected_.size());
        for (size_t index = 0; index < choices_.size(); ++index)
            choices_[index] = index;
        const expr* result = detected_[choose_.choose(choices_, choices_)]();
        DEBUG_ASSERT(result != nullptr);
        if (!reached_.reached(result))
            set_parent_.set_parent(result, current);
        current = result;
        const size_t cost = measure_cost_.measure_cost(result);
        if (cost < smallest_cost)
            smallest_cost = cost;
        if (cost >= best_cost_.best_cost())
            continue;
        set_best_.set_best(result, cost);
    }
    set_value_.set_value(static_cast<double>(initial_cost_ - smallest_cost) / static_cast<double>(initial_cost_));
    terminate_.terminate();
    count_step_.count_step();
    return true;
}

#undef MCTS_SIMULATOR
#undef MCTS_SIMULATOR_TEMPLATE

#endif
