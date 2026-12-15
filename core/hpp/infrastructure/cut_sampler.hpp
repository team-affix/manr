#ifndef CUT_SAMPLER_HPP
#define CUT_SAMPLER_HPP

#include <algorithm>
#include <cstddef>
#include <utility>
#include <vector>
#include "value_objects/cut.hpp"
#include "value_objects/expression.hpp"

// How many cuts one look at the model takes, unless the caller says otherwise.
inline constexpr size_t k_core_default_sampled_cuts = 24;

// Finds a random sample of the model's cuts, each as likely, so a step is looked for in a few places at a time and
// one look stays cheap however large the model is. A model with fewer cuts gives them all.
template<typename IFindCuts, typename IDraw>
struct cut_sampler {
    cut_sampler(IFindCuts& find_cuts, IDraw& draw, size_t sampled_cuts = k_core_default_sampled_cuts);
    std::vector<cut> find_cuts(expression& model);
private:
    IFindCuts& find_cuts_;
    IDraw& draw_;
    size_t sampled_cuts_;
};

#define CUT_SAMPLER_TEMPLATE template<typename IFindCuts, typename IDraw>
#define CUT_SAMPLER cut_sampler<IFindCuts, IDraw>

CUT_SAMPLER_TEMPLATE
CUT_SAMPLER::cut_sampler(IFindCuts& find_cuts, IDraw& draw, size_t sampled_cuts)
    : find_cuts_(find_cuts)
    , draw_(draw)
    , sampled_cuts_(sampled_cuts) {}

CUT_SAMPLER_TEMPLATE
std::vector<cut> CUT_SAMPLER::find_cuts(expression& model) {
    std::vector<cut> cuts = find_cuts_.find_cuts(model);
    // A partial shuffle: the first places each take a random cut from those not taken yet.
    const size_t taken = std::min(sampled_cuts_, cuts.size());
    for (size_t place = 0; place < taken; ++place)
        std::swap(cuts[place], cuts[place + draw_.draw(cuts.size() - place)]);
    cuts.resize(taken);
    return cuts;
}

#undef CUT_SAMPLER_TEMPLATE
#undef CUT_SAMPLER

#endif
