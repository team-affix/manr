#ifndef SLACK_FINDER_HPP
#define SLACK_FINDER_HPP

#include <cstddef>
#include "value_objects/evaluation.hpp"
#include "debug_assert.hpp"

// Finds a trace record's slack: the steps of the budget it does not take.
template<typename IGetBudget, typename ICountSteps>
struct slack_finder {
    slack_finder(IGetBudget& get_budget, ICountSteps& count_steps);
    size_t find_slack(const record& root) const;
private:
    IGetBudget& get_budget_;
    ICountSteps& count_steps_;
};

#define SLACK_FINDER_TEMPLATE template<typename IGetBudget, typename ICountSteps>
#define SLACK_FINDER slack_finder<IGetBudget, ICountSteps>

SLACK_FINDER_TEMPLATE
SLACK_FINDER::slack_finder(IGetBudget& get_budget, ICountSteps& count_steps)
    : get_budget_(get_budget)
    , count_steps_(count_steps) {}

SLACK_FINDER_TEMPLATE
size_t SLACK_FINDER::find_slack(const record& root) const {
    const size_t budget = get_budget_.get_budget();
    const size_t steps = count_steps_.count_steps(root);
    DEBUG_ASSERT(steps <= budget);
    return budget - steps;
}

#undef SLACK_FINDER_TEMPLATE
#undef SLACK_FINDER

#endif
