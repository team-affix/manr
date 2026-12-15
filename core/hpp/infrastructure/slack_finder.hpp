#ifndef SLACK_FINDER_HPP
#define SLACK_FINDER_HPP

#include <cstddef>
#include "value_objects/evaluation.hpp"
#include "debug_assert.hpp"

// Finds a trace record's slack: the steps of the budget it does not take, from the steps the trace keeps for it. A
// debug build counts them afresh too, to prove the kept total right.
template<typename IGetBudget, typename IGetSteps, typename ICountSteps>
struct slack_finder {
    slack_finder(IGetBudget& get_budget, IGetSteps& get_steps, ICountSteps& count_steps);
    size_t find_slack(const record& root) const;
private:
    IGetBudget& get_budget_;
    IGetSteps& get_steps_;
    ICountSteps& count_steps_;
};

#define SLACK_FINDER_TEMPLATE template<typename IGetBudget, typename IGetSteps, typename ICountSteps>
#define SLACK_FINDER slack_finder<IGetBudget, IGetSteps, ICountSteps>

SLACK_FINDER_TEMPLATE
SLACK_FINDER::slack_finder(IGetBudget& get_budget, IGetSteps& get_steps, ICountSteps& count_steps)
    : get_budget_(get_budget)
    , get_steps_(get_steps)
    , count_steps_(count_steps) {}

SLACK_FINDER_TEMPLATE
size_t SLACK_FINDER::find_slack(const record& root) const {
    const size_t budget = get_budget_.get_budget();
    const size_t steps = get_steps_.get_steps(root);
    DEBUG_ASSERT(steps == count_steps_.count_steps(root));
    DEBUG_ASSERT(steps <= budget);
    return budget - steps;
}

#undef SLACK_FINDER_TEMPLATE
#undef SLACK_FINDER

#endif
