#ifndef DAG_WIRED_SYNTHESIS_PERTURBER_HPP
#define DAG_WIRED_SYNTHESIS_PERTURBER_HPP

#include <memory>
#include <optional>
#include <utility>
#include <vector>
#include "value_objects/dag_cut.hpp"
#include "value_objects/dag_usage.hpp"
#include "value_objects/example.hpp"
#include "value_objects/expression.hpp"
#include "value_objects/function_definition.hpp"
#include "value_objects/node_id.hpp"
#include "value_objects/traced_cut.hpp"
#include "value_objects/wire_request.hpp"

// Synthesizes a random cut of shared syntax anew from wires chosen for it: the candidates for a wire are found, every
// registered proposer proposes sets of them that suffice (one may be the cut's own), one set is chosen and the cut is
// rewired to read it; then, as the plain synthesis move does, candidates are synthesized from the rewired cut's rows
// and one is written in place of the usages of its root, or the cut is kept, chosen at random with a smaller model
// likelier. With no proposal the cut keeps its own wires. A cut that is kept cools its root, so it is drawn less.
// Counts the cuts rewired and, of those, the ones written. Returns whether the model changed.
template<typename IMakeCut, typename IReadCut, typename IFindWireCandidates, typename ICollectWireProposals,
         typename IChooseWires, typename IRewireCut, typename IDeduplicateRows, typename ICollectCandidates,
         typename IChooseCandidate, typename ITryWriteCandidate, typename ICoolNode, typename IIncrementRewired,
         typename IIncrementWritten>
struct dag_wired_synthesis_perturber {
    dag_wired_synthesis_perturber(IMakeCut& make_cut, IReadCut& read_cut, IFindWireCandidates& find_wire_candidates,
                                  ICollectWireProposals& collect_wire_proposals, IChooseWires& choose_wires,
                                  IRewireCut& rewire_cut, IDeduplicateRows& deduplicate_rows,
                                  ICollectCandidates& collect_candidates, IChooseCandidate& choose_candidate,
                                  ITryWriteCandidate& try_write_candidate, ICoolNode& cool_node,
                                  IIncrementRewired& increment_rewired, IIncrementWritten& increment_written);
    bool perturb_synthesis(expression& model);
private:
    IMakeCut& make_cut_;
    IReadCut& read_cut_;
    IFindWireCandidates& find_wire_candidates_;
    ICollectWireProposals& collect_wire_proposals_;
    IChooseWires& choose_wires_;
    IRewireCut& rewire_cut_;
    IDeduplicateRows& deduplicate_rows_;
    ICollectCandidates& collect_candidates_;
    IChooseCandidate& choose_candidate_;
    ITryWriteCandidate& try_write_candidate_;
    ICoolNode& cool_node_;
    IIncrementRewired& increment_rewired_;
    IIncrementWritten& increment_written_;
};

#define DAG_WIRED_SYNTHESIS_PERTURBER_TEMPLATE                                                                        \
    template<typename IMakeCut, typename IReadCut, typename IFindWireCandidates, typename ICollectWireProposals,     \
             typename IChooseWires, typename IRewireCut, typename IDeduplicateRows, typename ICollectCandidates,      \
             typename IChooseCandidate, typename ITryWriteCandidate, typename ICoolNode, typename IIncrementRewired,  \
             typename IIncrementWritten>
#define DAG_WIRED_SYNTHESIS_PERTURBER                                                                                 \
    dag_wired_synthesis_perturber<IMakeCut, IReadCut, IFindWireCandidates, ICollectWireProposals, IChooseWires,      \
                                  IRewireCut, IDeduplicateRows, ICollectCandidates, IChooseCandidate,               \
                                  ITryWriteCandidate, ICoolNode, IIncrementRewired, IIncrementWritten>

DAG_WIRED_SYNTHESIS_PERTURBER_TEMPLATE
DAG_WIRED_SYNTHESIS_PERTURBER::dag_wired_synthesis_perturber(
    IMakeCut& make_cut, IReadCut& read_cut, IFindWireCandidates& find_wire_candidates,
    ICollectWireProposals& collect_wire_proposals, IChooseWires& choose_wires, IRewireCut& rewire_cut,
    IDeduplicateRows& deduplicate_rows, ICollectCandidates& collect_candidates, IChooseCandidate& choose_candidate,
    ITryWriteCandidate& try_write_candidate, ICoolNode& cool_node, IIncrementRewired& increment_rewired,
    IIncrementWritten& increment_written)
    : make_cut_(make_cut)
    , read_cut_(read_cut)
    , find_wire_candidates_(find_wire_candidates)
    , collect_wire_proposals_(collect_wire_proposals)
    , choose_wires_(choose_wires)
    , rewire_cut_(rewire_cut)
    , deduplicate_rows_(deduplicate_rows)
    , collect_candidates_(collect_candidates)
    , choose_candidate_(choose_candidate)
    , try_write_candidate_(try_write_candidate)
    , cool_node_(cool_node)
    , increment_rewired_(increment_rewired)
    , increment_written_(increment_written) {}

DAG_WIRED_SYNTHESIS_PERTURBER_TEMPLATE
bool DAG_WIRED_SYNTHESIS_PERTURBER::perturb_synthesis(expression& model) {
    const std::optional<dag_cut> made = make_cut_.make_cut(model);
    if (!made.has_value()) return false;
    traced_cut traced = read_cut_.read_cut(made.value().cut);
    bool rewired = false;
    if (!traced.rows.empty()) {
        const std::vector<node_id> candidates = find_wire_candidates_.find_candidates(traced);
        const wire_request request{.candidates = &candidates,
                                   .current = &traced.region.edges,
                                   .rows = &traced.rows,
                                   .reads_arguments = traced.region.reads_arguments};
        const std::vector<std::vector<node_id>> proposals = collect_wire_proposals_.collect_proposals(request);
        if (!proposals.empty()) {
            const std::vector<node_id> chosen = choose_wires_.choose_wires(proposals);
            rewired = chosen != traced.region.edges;
            if (rewired) traced = rewire_cut_.rewire_cut(traced, chosen);
        }
    }
    if (rewired) increment_rewired_.increment_rewired();
    const std::vector<example> rows = deduplicate_rows_.deduplicate_rows(traced.rows);
    std::vector<std::shared_ptr<const function_definition>> candidates;
    if (!rows.empty()) candidates = collect_candidates_.collect_candidates(traced.signature, rows);
    const std::vector<dag_usage>& usages = made.value().usages;
    std::shared_ptr<const function_definition> chosen =
        candidates.empty() ? nullptr : choose_candidate_.choose_candidate(traced, usages, candidates);
    const bool changed =
        chosen != nullptr && try_write_candidate_.try_write_candidate(traced, usages, std::move(chosen));
    if (changed && rewired) increment_written_.increment_written();
    if (!changed) cool_node_.cool_node(made.value().cut.root);
    return changed;
}

#undef DAG_WIRED_SYNTHESIS_PERTURBER_TEMPLATE
#undef DAG_WIRED_SYNTHESIS_PERTURBER

#endif
