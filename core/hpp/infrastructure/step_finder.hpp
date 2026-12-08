#ifndef STEP_FINDER_HPP
#define STEP_FINDER_HPP

#include <memory>
#include <optional>
#include <typeindex>
#include <utility>
#include <variant>
#include <vector>
#include "value_objects/cut.hpp"
#include "value_objects/example.hpp"
#include "value_objects/expression.hpp"
#include "value_objects/function_definition.hpp"
#include "value_objects/step.hpp"
#include "value_objects/traced_cut.hpp"
#include "value_objects/type.hpp"

// Finds the step that saves the most nodes: for every cut of the model, the candidates proposed from the inputs the
// cut sees and the outputs it gives there, and the rewrites read from the cut's own syntax, each weighed by its gain
// and, if it gains, fitted by the one rule. The stopper decides whether the first gaining step is taken or every one
// is weighed.
template<typename IFindCuts, typename IReadCut, typename IDeduplicate, typename ICollectCandidates,
         typename IRewriteCut, typename IFindGain, typename IFitCandidate, typename IStopSearch>
struct step_finder {
    step_finder(IFindCuts& find_cuts, IReadCut& read_cut, IDeduplicate& deduplicate,
                ICollectCandidates& collect_candidates, IRewriteCut& rewrite_cut, IFindGain& find_gain,
                IFitCandidate& fit_candidate, IStopSearch& stop_search);
    std::optional<step> find_step(expression& model) const;
private:
    IFindCuts& find_cuts_;
    IReadCut& read_cut_;
    IDeduplicate& deduplicate_;
    ICollectCandidates& collect_candidates_;
    IRewriteCut& rewrite_cut_;
    IFindGain& find_gain_;
    IFitCandidate& fit_candidate_;
    IStopSearch& stop_search_;
};

#define STEP_FINDER_TEMPLATE                                                                                        \
    template<typename IFindCuts, typename IReadCut, typename IDeduplicate, typename ICollectCandidates,             \
             typename IRewriteCut, typename IFindGain, typename IFitCandidate, typename IStopSearch>
#define STEP_FINDER                                                                                                 \
    step_finder<IFindCuts, IReadCut, IDeduplicate, ICollectCandidates, IRewriteCut, IFindGain, IFitCandidate,      \
                IStopSearch>

STEP_FINDER_TEMPLATE
STEP_FINDER::step_finder(IFindCuts& find_cuts, IReadCut& read_cut, IDeduplicate& deduplicate,
                         ICollectCandidates& collect_candidates, IRewriteCut& rewrite_cut, IFindGain& find_gain,
                         IFitCandidate& fit_candidate, IStopSearch& stop_search)
    : find_cuts_(find_cuts)
    , read_cut_(read_cut)
    , deduplicate_(deduplicate)
    , collect_candidates_(collect_candidates)
    , rewrite_cut_(rewrite_cut)
    , find_gain_(find_gain)
    , fit_candidate_(fit_candidate)
    , stop_search_(stop_search) {}

STEP_FINDER_TEMPLATE
std::optional<step> STEP_FINDER::find_step(expression& model) const {
    std::optional<step> best;
    for (const cut& found : find_cuts_.find_cuts(model)) {
        const traced_cut traced = read_cut_.read_cut(found);
        const bool gives_values = std::holds_alternative<std::type_index>(traced.signature.return_type->content);
        if (traced.rows.empty() || !gives_values) continue;
        std::vector<example> rows;
        for (const cut_row& row : traced.rows)
            rows.push_back(row.example);
        const std::vector<example> seen = deduplicate_.deduplicate(traced.signature, rows);
        std::vector<std::shared_ptr<const function_definition>> candidates = rewrite_cut_.rewrite_cut(traced);
        for (std::shared_ptr<const function_definition>& collected :
             collect_candidates_.collect_candidates(traced.signature, seen))
            candidates.push_back(std::move(collected));
        for (std::shared_ptr<const function_definition>& candidate : candidates) {
            const std::optional<long long> gain = find_gain_.find_gain(traced, *candidate, model);
            const long long least = best.has_value() ? best.value().gain : 0;
            if (!gain.has_value() || gain.value() <= least) continue;
            std::optional<replacement> fitted = fit_candidate_.fit_candidate(traced, std::move(candidate));
            if (!fitted.has_value()) continue;
            best = step{.replacement = std::move(fitted.value()), .gain = gain.value()};
            if (stop_search_.stop_search()) return best;
        }
    }
    return best;
}

#undef STEP_FINDER_TEMPLATE
#undef STEP_FINDER

#endif
