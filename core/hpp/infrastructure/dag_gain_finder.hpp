#ifndef DAG_GAIN_FINDER_HPP
#define DAG_GAIN_FINDER_HPP

#include <optional>
#include <vector>
#include "value_objects/dag_usage.hpp"
#include "value_objects/dag_write_plan.hpp"
#include "value_objects/function_definition.hpp"
#include "value_objects/traced_cut.hpp"

// Finds how many nodes the model loses if a candidate takes the chosen usages of a cut's root in shared syntax, from
// the write's plan: the nodes freed less those added, the helpers' counted with them. Returns nothing when the
// candidate cannot be written.
template<typename IPlanWrite>
struct dag_gain_finder {
    dag_gain_finder(IPlanWrite& plan_write);
    std::optional<long long> find_gain(const traced_cut& traced, const std::vector<dag_usage>& usages,
                                       const function_definition& candidate) const;
private:
    IPlanWrite& plan_write_;
};

#define DAG_GAIN_FINDER_TEMPLATE template<typename IPlanWrite>
#define DAG_GAIN_FINDER dag_gain_finder<IPlanWrite>

DAG_GAIN_FINDER_TEMPLATE
DAG_GAIN_FINDER::dag_gain_finder(IPlanWrite& plan_write)
    : plan_write_(plan_write) {}

DAG_GAIN_FINDER_TEMPLATE
std::optional<long long> DAG_GAIN_FINDER::find_gain(const traced_cut& traced, const std::vector<dag_usage>& usages,
                                                   const function_definition& candidate) const {
    const std::optional<dag_write_plan> planned = plan_write_.plan_write(traced, usages, candidate);
    if (!planned.has_value()) return std::nullopt;
    const dag_write_plan& plan = planned.value();
    const long long freed = static_cast<long long>(plan.freed.size() + plan.helper_nodes_freed);
    const long long added = static_cast<long long>(plan.added + plan.helper_nodes_added);
    return freed - added;
}

#undef DAG_GAIN_FINDER_TEMPLATE
#undef DAG_GAIN_FINDER

#endif
