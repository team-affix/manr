#ifndef DAG_CANDIDATE_CHOOSER_HPP
#define DAG_CANDIDATE_CHOOSER_HPP

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <memory>
#include <optional>
#include <vector>
#include "value_objects/choice_options.hpp"
#include "value_objects/dag_usage.hpp"
#include "value_objects/function_definition.hpp"
#include "value_objects/traced_cut.hpp"
#include "debug_assert.hpp"

// Chooses what takes the chosen usages of a cut's root in shared syntax: one of some candidates, or the cut as it is.
// Each option is as likely as e^(gain / temperature), its gain being the nodes the model loses by it (none for the cut
// as it is), shared among the options of that gain: a smaller model is much likelier, and how much is the temperature's to say; a larger one still has its
// chance, and how many options share a gain does not change how likely that gain is. The temperature is read afresh
// for every choice, and the option is chosen, not drawn. A candidate that cannot be written is no option; with no
// other, the cut stays as it is without a choice. Returns the candidate chosen, or nothing for the
// cut as it is. There must be one candidate at least.
template<typename IFindGain, typename IGetTemperature, typename IChoose>
struct dag_candidate_chooser {
    dag_candidate_chooser(IFindGain& find_gain, IGetTemperature& get_temperature, IChoose& choose);
    std::shared_ptr<const function_definition> choose_candidate(
        const traced_cut& traced, const std::vector<dag_usage>& usages,
        const std::vector<std::shared_ptr<const function_definition>>& candidates);
private:
    // The weight of the best option.
    static constexpr size_t k_resolution = 1000000000;

    IFindGain& find_gain_;
    IGetTemperature& get_temperature_;
    IChoose& choose_;
};

#define DAG_CANDIDATE_CHOOSER_TEMPLATE template<typename IFindGain, typename IGetTemperature, typename IChoose>
#define DAG_CANDIDATE_CHOOSER dag_candidate_chooser<IFindGain, IGetTemperature, IChoose>

DAG_CANDIDATE_CHOOSER_TEMPLATE
DAG_CANDIDATE_CHOOSER::dag_candidate_chooser(IFindGain& find_gain, IGetTemperature& get_temperature, IChoose& choose)
    : find_gain_(find_gain)
    , get_temperature_(get_temperature)
    , choose_(choose) {}

// Weighs each gain against the best, so the best weighs the resolution and no weight overflows; an option's weight is
// its gain's over how many options share it, and never rounds to nothing. The options are offered in one choice: the
// cut as it is first, then the candidates that can be written, in their order.
DAG_CANDIDATE_CHOOSER_TEMPLATE
std::shared_ptr<const function_definition> DAG_CANDIDATE_CHOOSER::choose_candidate(
    const traced_cut& traced, const std::vector<dag_usage>& usages,
    const std::vector<std::shared_ptr<const function_definition>>& candidates) {
    DEBUG_ASSERT(!candidates.empty());
    std::vector<std::shared_ptr<const function_definition>> options{nullptr};
    std::vector<long long> gains{0};
    for (const std::shared_ptr<const function_definition>& candidate : candidates) {
        const std::optional<long long> found = find_gain_.find_gain(traced, usages, *candidate);
        if (!found.has_value()) continue;
        options.push_back(candidate);
        gains.push_back(found.value());
    }
    if (options.size() == 1) return nullptr;
    const long long best = *std::max_element(gains.begin(), gains.end());
    const double temperature = get_temperature_.get_temperature();
    std::vector<size_t> weights;
    for (const long long gain : gains) {
        const double shared = static_cast<double>(std::count(gains.begin(), gains.end(), gain));
        const double weight = std::exp(static_cast<double>(gain - best) / temperature) / shared;
        weights.push_back(std::max<size_t>(1, static_cast<size_t>(weight * static_cast<double>(k_resolution))));
    }
    return options[choose_.choose(choice_options{.count = options.size(), .weights = weights})];
}

#undef DAG_CANDIDATE_CHOOSER_TEMPLATE
#undef DAG_CANDIDATE_CHOOSER

#endif
