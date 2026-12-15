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

// Chooses what takes a cut's place: one of some candidates, or the cut as it is, each as likely as e^(gain /
// temperature), its gain the nodes the model loses by it (none for the cut as it is): a smaller model is much likelier,
// and how much is the temperature's to say (an option `n` nodes larger than another is e^(n / temperature) times less
// likely); a larger one still has its chance. A candidate whose call could not be inlined is no option. Returns the
// candidate chosen, or nothing for the cut as it is. There must be one candidate at least.
template<typename IFindGain, typename IDraw>
struct candidate_chooser {
    candidate_chooser(IFindGain& find_gain, IDraw& draw, double temperature);
    std::shared_ptr<const function_definition> choose_candidate(
        const traced_cut& traced, const std::vector<std::shared_ptr<const function_definition>>& candidates);
private:
    // How finely a draw splits the total weight.
    static constexpr size_t k_resolution = 1000000000;

    IFindGain& find_gain_;
    IDraw& draw_;
    double temperature_;
};

#define CANDIDATE_CHOOSER_TEMPLATE template<typename IFindGain, typename IDraw>
#define CANDIDATE_CHOOSER candidate_chooser<IFindGain, IDraw>

CANDIDATE_CHOOSER_TEMPLATE
CANDIDATE_CHOOSER::candidate_chooser(IFindGain& find_gain, IDraw& draw, double temperature)
    : find_gain_(find_gain)
    , draw_(draw)
    , temperature_(temperature) {}

// Weighs each option against the best, so the best weighs 1 and no weight overflows or rounds to zero. The cut as it
// is comes first, then the candidates in their order.
CANDIDATE_CHOOSER_TEMPLATE
std::shared_ptr<const function_definition> CANDIDATE_CHOOSER::choose_candidate(
    const traced_cut& traced, const std::vector<std::shared_ptr<const function_definition>>& candidates) {
    DEBUG_ASSERT(!candidates.empty());
    std::vector<std::shared_ptr<const function_definition>> options{nullptr};
    std::vector<long long> gains{0};
    for (const std::shared_ptr<const function_definition>& candidate : candidates) {
        const std::optional<long long> gain = find_gain_.find_gain(traced, *candidate);
        if (!gain.has_value()) continue;
        options.push_back(candidate);
        gains.push_back(gain.value());
    }
    const long long best = *std::max_element(gains.begin(), gains.end());
    std::vector<double> weights;
    double total = 0;
    for (const long long gain : gains) {
        weights.push_back(std::exp(static_cast<double>(gain - best) / temperature_));
        total += weights.back();
    }
    double drawn = static_cast<double>(draw_.draw(k_resolution)) / static_cast<double>(k_resolution) * total;
    for (size_t index = 0; index < options.size(); ++index) {
        if (drawn < weights[index]) return options[index];
        drawn -= weights[index];
    }
    return options.back();
}

#undef CANDIDATE_CHOOSER_TEMPLATE
#undef CANDIDATE_CHOOSER

#endif
