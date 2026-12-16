#ifndef SYNTHESIS_PERTURBER_HPP
#define SYNTHESIS_PERTURBER_HPP

#include <memory>
#include <optional>
#include <utility>
#include <vector>
#include "value_objects/cut.hpp"
#include "value_objects/cut_row.hpp"
#include "value_objects/example.hpp"
#include "value_objects/expression.hpp"
#include "value_objects/function_definition.hpp"
#include "value_objects/traced_cut.hpp"

// Synthesizes a random cut of the model anew from the rows it sees alone, and writes one of the candidates in its
// place, or keeps the cut as it is, chosen at random with a smaller model likelier: inputs the cut never sees are free,
// so what comes back may be wider, and larger, than the cut. A cut that is kept as it is cools its root, so it is
// drawn less. Returns whether the model changed.
template<typename IMakeCut, typename IReadCut, typename ITransposeColumns, typename IDeduplicate,
         typename ICollectCandidates,
         typename IChooseCandidate, typename ITryWriteCandidate, typename ICoolNode>
struct synthesis_perturber {
    synthesis_perturber(IMakeCut& make_cut, IReadCut& read_cut, ITransposeColumns& transpose_columns,
                        IDeduplicate& deduplicate,
                        ICollectCandidates& collect_candidates, IChooseCandidate& choose_candidate,
                        ITryWriteCandidate& try_write_candidate, ICoolNode& cool_node);
    bool perturb_synthesis(expression& model);
private:
    IMakeCut& make_cut_;
    IReadCut& read_cut_;
    ITransposeColumns& transpose_columns_;
    IDeduplicate& deduplicate_;
    ICollectCandidates& collect_candidates_;
    IChooseCandidate& choose_candidate_;
    ITryWriteCandidate& try_write_candidate_;
    ICoolNode& cool_node_;
};

#define SYNTHESIS_PERTURBER_TEMPLATE                                                                                 \
    template<typename IMakeCut, typename IReadCut, typename ITransposeColumns, typename IDeduplicate,                \
             typename ICollectCandidates, typename IChooseCandidate, typename ITryWriteCandidate, typename ICoolNode>
#define SYNTHESIS_PERTURBER                                                                                          \
    synthesis_perturber<IMakeCut, IReadCut, ITransposeColumns, IDeduplicate, ICollectCandidates, IChooseCandidate,   \
                        ITryWriteCandidate, ICoolNode>

SYNTHESIS_PERTURBER_TEMPLATE
SYNTHESIS_PERTURBER::synthesis_perturber(IMakeCut& make_cut, IReadCut& read_cut,
                                         ITransposeColumns& transpose_columns, IDeduplicate& deduplicate,
                                         ICollectCandidates& collect_candidates,
                                         IChooseCandidate& choose_candidate,
                                         ITryWriteCandidate& try_write_candidate, ICoolNode& cool_node)
    : make_cut_(make_cut)
    , read_cut_(read_cut)
    , transpose_columns_(transpose_columns)
    , deduplicate_(deduplicate)
    , collect_candidates_(collect_candidates)
    , choose_candidate_(choose_candidate)
    , try_write_candidate_(try_write_candidate)
    , cool_node_(cool_node) {}

SYNTHESIS_PERTURBER_TEMPLATE
bool SYNTHESIS_PERTURBER::perturb_synthesis(expression& model) {
    const std::optional<cut> made = make_cut_.make_cut(model);
    if (!made.has_value()) return false;
    const traced_cut traced = read_cut_.read_cut(made.value());
    std::vector<example> rows;
    for (const cut_row& row : traced.rows) {
        const std::vector<example> transposed = transpose_columns_.transpose_columns(row.seen);
        rows.insert(rows.end(), transposed.begin(), transposed.end());
    }
    std::vector<std::shared_ptr<const function_definition>> candidates;
    if (!rows.empty())
        candidates = collect_candidates_.collect_candidates(traced.signature, deduplicate_.deduplicate(rows));
    std::shared_ptr<const function_definition> chosen =
        candidates.empty() ? nullptr : choose_candidate_.choose_candidate(traced, candidates);
    const bool changed = chosen != nullptr && try_write_candidate_.try_write_candidate(traced, std::move(chosen));
    if (!changed) cool_node_.cool_node(made.value().root);
    return changed;
}

#undef SYNTHESIS_PERTURBER_TEMPLATE
#undef SYNTHESIS_PERTURBER

#endif
