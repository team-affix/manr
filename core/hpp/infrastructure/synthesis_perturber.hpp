#ifndef SYNTHESIS_PERTURBER_HPP
#define SYNTHESIS_PERTURBER_HPP

#include <memory>
#include <vector>
#include "value_objects/cut.hpp"
#include "value_objects/cut_row.hpp"
#include "value_objects/example.hpp"
#include "value_objects/expression.hpp"
#include "value_objects/function_definition.hpp"
#include "value_objects/traced_cut.hpp"

// Synthesizes a random cut of the model anew from the rows it sees alone, and tries one of the candidates in its
// place, chosen at random with smaller ones likelier: inputs the cut never sees are free, so what comes back may be
// wider, and larger, than the cut. Returns whether the model changed.
template<typename IFindCuts, typename IReadCut, typename IDeduplicate, typename ICollectCandidates,
         typename IChooseCandidate, typename ITryWriteCandidate, typename IDraw>
struct synthesis_perturber {
    synthesis_perturber(IFindCuts& find_cuts, IReadCut& read_cut, IDeduplicate& deduplicate,
                        ICollectCandidates& collect_candidates, IChooseCandidate& choose_candidate,
                        ITryWriteCandidate& try_write_candidate, IDraw& draw);
    bool perturb_synthesis(expression& model);
private:
    IFindCuts& find_cuts_;
    IReadCut& read_cut_;
    IDeduplicate& deduplicate_;
    ICollectCandidates& collect_candidates_;
    IChooseCandidate& choose_candidate_;
    ITryWriteCandidate& try_write_candidate_;
    IDraw& draw_;
};

#define SYNTHESIS_PERTURBER_TEMPLATE                                                                               \
    template<typename IFindCuts, typename IReadCut, typename IDeduplicate, typename ICollectCandidates,           \
             typename IChooseCandidate, typename ITryWriteCandidate, typename IDraw>
#define SYNTHESIS_PERTURBER                                                                                        \
    synthesis_perturber<IFindCuts, IReadCut, IDeduplicate, ICollectCandidates, IChooseCandidate, ITryWriteCandidate, \
                        IDraw>

SYNTHESIS_PERTURBER_TEMPLATE
SYNTHESIS_PERTURBER::synthesis_perturber(IFindCuts& find_cuts, IReadCut& read_cut, IDeduplicate& deduplicate,
                                         ICollectCandidates& collect_candidates,
                                         IChooseCandidate& choose_candidate,
                                         ITryWriteCandidate& try_write_candidate, IDraw& draw)
    : find_cuts_(find_cuts)
    , read_cut_(read_cut)
    , deduplicate_(deduplicate)
    , collect_candidates_(collect_candidates)
    , choose_candidate_(choose_candidate)
    , try_write_candidate_(try_write_candidate)
    , draw_(draw) {}

SYNTHESIS_PERTURBER_TEMPLATE
bool SYNTHESIS_PERTURBER::perturb_synthesis(expression& model) {
    const std::vector<cut> cuts = find_cuts_.find_cuts(model);
    if (cuts.empty()) return false;
    const traced_cut traced = read_cut_.read_cut(cuts[draw_.draw(cuts.size())]);
    if (traced.rows.empty()) return false;
    std::vector<example> rows;
    for (const cut_row& row : traced.rows)
        rows.push_back(row.example);
    std::vector<std::shared_ptr<const function_definition>> candidates =
        collect_candidates_.collect_candidates(traced.signature, deduplicate_.deduplicate(rows));
    if (candidates.empty()) return false;
    return try_write_candidate_.try_write_candidate(traced, choose_candidate_.choose_candidate(candidates), model);
}

#undef SYNTHESIS_PERTURBER_TEMPLATE
#undef SYNTHESIS_PERTURBER

#endif
