#ifndef DAG_SYNTHESIS_PERTURBER_HPP
#define DAG_SYNTHESIS_PERTURBER_HPP

#include <memory>
#include <optional>
#include <utility>
#include <vector>
#include "value_objects/cut_row.hpp"
#include "value_objects/dag_cut.hpp"
#include "value_objects/example.hpp"
#include "value_objects/expression.hpp"
#include "value_objects/function_definition.hpp"
#include "value_objects/traced_cut.hpp"

// Synthesizes a random cut of shared syntax anew from the rows it sees alone, and writes one of the candidates in place
// of the usages of its root the cut took, or keeps the cut as it is, chosen at random with a smaller model likelier.
// A cut that is kept as it is cools its root, so it is drawn less. Returns whether the model changed.
template<typename IMakeCut, typename IReadCut, typename ITransposeColumns, typename IDeduplicate,
         typename ICollectCandidates, typename IChooseCandidate, typename ITryWriteCandidate, typename ICoolNode>
struct dag_synthesis_perturber {
    dag_synthesis_perturber(IMakeCut& make_cut, IReadCut& read_cut, ITransposeColumns& transpose_columns,
                            IDeduplicate& deduplicate, ICollectCandidates& collect_candidates,
                            IChooseCandidate& choose_candidate, ITryWriteCandidate& try_write_candidate,
                            ICoolNode& cool_node);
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

#define DAG_SYNTHESIS_PERTURBER_TEMPLATE                                                                             \
    template<typename IMakeCut, typename IReadCut, typename ITransposeColumns, typename IDeduplicate,                \
             typename ICollectCandidates, typename IChooseCandidate, typename ITryWriteCandidate, typename ICoolNode>
#define DAG_SYNTHESIS_PERTURBER                                                                                      \
    dag_synthesis_perturber<IMakeCut, IReadCut, ITransposeColumns, IDeduplicate, ICollectCandidates,                 \
                            IChooseCandidate, ITryWriteCandidate, ICoolNode>

DAG_SYNTHESIS_PERTURBER_TEMPLATE
DAG_SYNTHESIS_PERTURBER::dag_synthesis_perturber(IMakeCut& make_cut, IReadCut& read_cut,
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

DAG_SYNTHESIS_PERTURBER_TEMPLATE
bool DAG_SYNTHESIS_PERTURBER::perturb_synthesis(expression& model) {
    const std::optional<dag_cut> made = make_cut_.make_cut(model);
    if (!made.has_value()) return false;
    const traced_cut traced = read_cut_.read_cut(made.value().cut);
    std::vector<example> rows;
    for (const cut_row& row : traced.rows) {
        const std::vector<example> transposed = transpose_columns_.transpose_columns(row.seen);
        rows.insert(rows.end(), transposed.begin(), transposed.end());
    }
    std::vector<std::shared_ptr<const function_definition>> candidates;
    if (!rows.empty())
        candidates = collect_candidates_.collect_candidates(traced.signature, deduplicate_.deduplicate(rows));
    const std::vector<dag_usage>& usages = made.value().usages;
    std::shared_ptr<const function_definition> chosen =
        candidates.empty() ? nullptr : choose_candidate_.choose_candidate(traced, usages, candidates);
    const bool changed =
        chosen != nullptr && try_write_candidate_.try_write_candidate(traced, usages, std::move(chosen));
    if (!changed) cool_node_.cool_node(made.value().cut.root);
    return changed;
}

#undef DAG_SYNTHESIS_PERTURBER_TEMPLATE
#undef DAG_SYNTHESIS_PERTURBER

#endif
