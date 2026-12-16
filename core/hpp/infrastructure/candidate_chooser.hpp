#ifndef CANDIDATE_CHOOSER_HPP
#define CANDIDATE_CHOOSER_HPP

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <memory>
#include <optional>
#include <vector>
#include "value_objects/function_definition.hpp"
#include "value_objects/traced_cut.hpp"
#include "debug_assert.hpp"

// Chooses what takes a cut's place: one of some candidates, or the cut as it is. The options are grouped by gain, the
// nodes the model loses by an option (none for the cut as it is), and a group is drawn first, each as likely as
// e^(gain / temperature), then one of its options, all alike: a smaller model is much likelier, and how much is the
// temperature's to say (a group `n` nodes larger than another is e^(n / temperature) times less likely); a larger one
// still has its chance, and how many options share a gain does not change how likely that gain is. The temperature is
// read afresh for every choice, so a schedule may change it. A candidate whose call could not be inlined is no option.
// Returns the candidate chosen, or nothing for the cut as it is. There must be one candidate at least.
template<typename IFindGain, typename IGetTemperature, typename IDraw>
struct candidate_chooser {
    candidate_chooser(IFindGain& find_gain, IGetTemperature& get_temperature, IDraw& draw);
    std::shared_ptr<const function_definition> choose_candidate(
        const traced_cut& traced, const std::vector<std::shared_ptr<const function_definition>>& candidates);
private:
    // How finely a draw splits the total weight.
    static constexpr size_t k_resolution = 1000000000;

    IFindGain& find_gain_;
    IGetTemperature& get_temperature_;
    IDraw& draw_;
};

#define CANDIDATE_CHOOSER_TEMPLATE template<typename IFindGain, typename IGetTemperature, typename IDraw>
#define CANDIDATE_CHOOSER candidate_chooser<IFindGain, IGetTemperature, IDraw>

CANDIDATE_CHOOSER_TEMPLATE
CANDIDATE_CHOOSER::candidate_chooser(IFindGain& find_gain, IGetTemperature& get_temperature, IDraw& draw)
    : find_gain_(find_gain)
    , get_temperature_(get_temperature)
    , draw_(draw) {}

// Weighs each gain against the best, so the best weighs 1 and no weight overflows or rounds to zero. The gains are in
// the order they first appear, and the options of one gain in theirs: the cut as it is comes first, then the candidates
// in their order. Only a gain several options share takes a second draw.
CANDIDATE_CHOOSER_TEMPLATE
std::shared_ptr<const function_definition> CANDIDATE_CHOOSER::choose_candidate(
    const traced_cut& traced, const std::vector<std::shared_ptr<const function_definition>>& candidates) {
    DEBUG_ASSERT(!candidates.empty());
    std::vector<long long> gains{0};
    std::vector<std::vector<std::shared_ptr<const function_definition>>> groups{{nullptr}};
    for (const std::shared_ptr<const function_definition>& candidate : candidates) {
        const std::optional<long long> gain = find_gain_.find_gain(traced, *candidate);
        if (!gain.has_value()) continue;
        const size_t group = std::find(gains.begin(), gains.end(), gain.value()) - gains.begin();
        if (group == gains.size()) {
            gains.push_back(gain.value());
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

#undef CANDIDATE_CHOOSER_TEMPLATE
#undef CANDIDATE_CHOOSER

#endif
