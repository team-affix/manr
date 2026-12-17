#ifndef DAG_CANDIDATE_CHOOSER_HPP
#define DAG_CANDIDATE_CHOOSER_HPP

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <memory>
#include <optional>
#include <vector>
#include "value_objects/dag_usage.hpp"
#include "value_objects/dag_write_plan.hpp"
#include "value_objects/function_definition.hpp"
#include "value_objects/traced_cut.hpp"
#include "debug_assert.hpp"

// Chooses what takes the chosen usages of a cut's root in shared syntax: one of some candidates, or the cut as it is.
// The options are grouped by gain, the nodes the model loses by an option as the write's plan counts them (none for
// the cut as it is), and a group is drawn first, each as likely as e^(gain / temperature), then one of its options, all
// alike: a smaller model is much likelier, and how much is the temperature's to say; a larger one still has its
// chance, and how many options share a gain does not change how likely that gain is. The temperature is read afresh
// for every choice. A candidate that cannot be written is no option. Returns the candidate chosen, or nothing for the
// cut as it is. There must be one candidate at least.
template<typename IPlanWrite, typename IGetTemperature, typename IDraw>
struct dag_candidate_chooser {
    dag_candidate_chooser(IPlanWrite& plan_write, IGetTemperature& get_temperature, IDraw& draw);
    std::shared_ptr<const function_definition> choose_candidate(
        const traced_cut& traced, const std::vector<dag_usage>& usages,
        const std::vector<std::shared_ptr<const function_definition>>& candidates);
private:
    // How finely a draw splits the total weight.
    static constexpr size_t k_resolution = 1000000000;

    IPlanWrite& plan_write_;
    IGetTemperature& get_temperature_;
    IDraw& draw_;
};

#define DAG_CANDIDATE_CHOOSER_TEMPLATE template<typename IPlanWrite, typename IGetTemperature, typename IDraw>
#define DAG_CANDIDATE_CHOOSER dag_candidate_chooser<IPlanWrite, IGetTemperature, IDraw>

DAG_CANDIDATE_CHOOSER_TEMPLATE
DAG_CANDIDATE_CHOOSER::dag_candidate_chooser(IPlanWrite& plan_write, IGetTemperature& get_temperature, IDraw& draw)
    : plan_write_(plan_write)
    , get_temperature_(get_temperature)
    , draw_(draw) {}

// Weighs each gain against the best, so the best weighs 1 and no weight overflows or rounds to zero. The gains are in
// the order they first appear, and the options of one gain in theirs: the cut as it is comes first, then the candidates
// in their order. Only a gain several options share takes a second draw.
DAG_CANDIDATE_CHOOSER_TEMPLATE
std::shared_ptr<const function_definition> DAG_CANDIDATE_CHOOSER::choose_candidate(
    const traced_cut& traced, const std::vector<dag_usage>& usages,
    const std::vector<std::shared_ptr<const function_definition>>& candidates) {
    DEBUG_ASSERT(!candidates.empty());
    std::vector<long long> gains{0};
    std::vector<std::vector<std::shared_ptr<const function_definition>>> groups{{nullptr}};
    for (const std::shared_ptr<const function_definition>& candidate : candidates) {
        const std::optional<dag_write_plan> planned = plan_write_.plan_write(traced, usages, *candidate);
        if (!planned.has_value()) continue;
        const long long gain =
            static_cast<long long>(planned.value().freed.size()) - static_cast<long long>(planned.value().added);
        const size_t group = std::find(gains.begin(), gains.end(), gain) - gains.begin();
        if (group == gains.size()) {
            gains.push_back(gain);
            groups.emplace_back();
        }
        groups[group].push_back(candidate);
    }
    const long long best = *std::max_element(gains.begin(), gains.end());
    const double temperature = get_temperature_.get_temperature();
    std::vector<double> weights;
    double total = 0;
    for (const long long gain : gains) {
        weights.push_back(std::exp(static_cast<double>(gain - best) / temperature));
        total += weights.back();
    }
    double drawn = static_cast<double>(draw_.draw(k_resolution)) / static_cast<double>(k_resolution) * total;
    size_t chosen = groups.size() - 1;
    for (size_t index = 0; index < groups.size(); ++index) {
        if (drawn < weights[index]) {
            chosen = index;
            break;
        }
        drawn -= weights[index];
    }
    const std::vector<std::shared_ptr<const function_definition>>& options = groups[chosen];
    if (options.size() == 1) return options.front();
    return options[draw_.draw(options.size())];
}

#undef DAG_CANDIDATE_CHOOSER_TEMPLATE
#undef DAG_CANDIDATE_CHOOSER

#endif
