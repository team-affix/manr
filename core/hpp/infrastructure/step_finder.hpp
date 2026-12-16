#ifndef STEP_FINDER_HPP
#define STEP_FINDER_HPP

#include <memory>
#include <optional>
#include <utility>
#include <variant>
#include <vector>
#include "value_objects/cut.hpp"
#include "value_objects/example.hpp"
#include "value_objects/expression.hpp"
#include "value_objects/function_definition.hpp"
#include "value_objects/step.hpp"
#include "value_objects/traced_cut.hpp"

// Finds the step that saves the most nodes: for every cut of the model, the candidates proposed from the inputs the
// cut sees and the outputs it gives there, and the rewrites read from the cut's own syntax, each weighed by its gain
// and, if it gains, fitted by the one rule. The stopper decides whether the first gaining step is taken or every one
// is weighed.
template<typename IFindCuts, typename IReadCut, typename ITransposeColumns, typename IDeduplicate,
         typename ICollectCandidates, typename IRewriteCut, typename IFindGain, typename IFitCandidate,
         typename IStopSearch>
struct step_finder {
    step_finder(IFindCuts& find_cuts, IReadCut& read_cut, ITransposeColumns& transpose_columns,
                IDeduplicate& deduplicate, ICollectCandidates& collect_candidates, IRewriteCut& rewrite_cut,
                IFindGain& find_gain, IFitCandidate& fit_candidate, IStopSearch& stop_search);
    std::optional<step> find_step(expression& model) const;
private:
    IFindCuts& find_cuts_;
    IReadCut& read_cut_;
    ITransposeColumns& transpose_columns_;
    IDeduplicate& deduplicate_;
    ICollectCandidates& collect_candidates_;
    IRewriteCut& rewrite_cut_;
    IFindGain& find_gain_;
    IFitCandidate& fit_candidate_;
    IStopSearch& stop_search_;
};

#define STEP_FINDER_TEMPLATE                                                                                         \
    template<typename IFindCuts, typename IReadCut, typename ITransposeColumns, typename IDeduplicate,               \
             typename ICollectCandidates, typename IRewriteCut, typename IFindGain, typename IFitCandidate,          \
             typename IStopSearch>
#define STEP_FINDER                                                                                                  \
    step_finder<IFindCuts, IReadCut, ITransposeColumns, IDeduplicate, ICollectCandidates, IRewriteCut, IFindGain,    \
                IFitCandidate, IStopSearch>

STEP_FINDER_TEMPLATE
STEP_FINDER::step_finder(IFindCuts& find_cuts, IReadCut& read_cut, ITransposeColumns& transpose_columns,
                         IDeduplicate& deduplicate, ICollectCandidates& collect_candidates,
                         IRewriteCut& rewrite_cut, IFindGain& find_gain, IFitCandidate& fit_candidate,
                         IStopSearch& stop_search)
    : find_cuts_(find_cuts)
    , read_cut_(read_cut)
    , transpose_columns_(transpose_columns)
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
        if (traced.rows.empty()) continue;
        std::vector<example> rows;
        for (const cut_row& row : traced.rows) {
            const std::vector<example> transposed = transpose_columns_.transpose_columns(row.seen);
            rows.insert(rows.end(), transposed.begin(), transposed.end());
        }
        const std::vector<example> seen = deduplicate_.deduplicate(rows);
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
