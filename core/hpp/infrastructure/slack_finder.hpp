#ifndef SLACK_FINDER_HPP
#define SLACK_FINDER_HPP

#include <cstddef>
#include "infrastructure/invocation.hpp"
#include "debug_assert.hpp"

// Finds a data row's slack: the steps of the budget it does not take.
template<typename IGetStepBudget, typename IGetSteps>
struct slack_finder {
    slack_finder(IGetStepBudget& get_step_budget, IGetSteps& get_steps);
    size_t find_slack(const invocation* root) const;
private:
    IGetStepBudget& get_step_budget_;
    IGetSteps& get_steps_;
};

#define SLACK_FINDER_TEMPLATE template<typename IGetStepBudget, typename IGetSteps>
#define SLACK_FINDER slack_finder<IGetStepBudget, IGetSteps>

SLACK_FINDER_TEMPLATE
SLACK_FINDER::slack_finder(IGetStepBudget& get_step_budget, IGetSteps& get_steps)
    : get_step_budget_(get_step_budget)
    , get_steps_(get_steps) {}

SLACK_FINDER_TEMPLATE
size_t SLACK_FINDER::find_slack(const invocation* root) const {
    const size_t step_budget = get_step_budget_.get_step_budget();
    const size_t steps = get_steps_.get_steps(root);
    DEBUG_ASSERT(steps <= step_budget);
    return step_budget - steps;
}

#undef SLACK_FINDER_TEMPLATE
#undef SLACK_FINDER

#endif
