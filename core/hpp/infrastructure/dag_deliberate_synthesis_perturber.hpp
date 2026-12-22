#ifndef DAG_DELIBERATE_SYNTHESIS_PERTURBER_HPP
#define DAG_DELIBERATE_SYNTHESIS_PERTURBER_HPP

#include <algorithm>
#include <cstddef>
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

// How many cuts one deliberate move weighs, unless the caller says otherwise.
inline constexpr size_t k_core_default_deliberate_cuts = 64;

// Synthesizes shared syntax anew where it pays most, found by looking before writing: many random cuts are drawn, each
// is read with its own wires and with every set of wires the registered proposers propose, candidates are synthesized
// from each reading's rows, and every candidate's gain (the nodes the model loses by it) is found on scratch. The one
// best of them all is written, if the move is accepted by its gain, as a merge is: one that saves nodes is likely, one
// that saves none or adds some still has its chance. The cuts not written are cooled, so they are drawn less: the
// others before the write, which may free their roots. Counts the cuts written that were rewired as rewired and
// written. Returns whether the model changed.
template<typename IMakeCut, typename IReadCut, typename IFindWireCandidates, typename ICollectWireProposals,
         typename IRewireCut, typename IDeduplicateRows, typename ICollectCandidates, typename IFindGain,
         typename IAcceptMove, typename ITryWriteCandidate, typename ICoolNode, typename IIncrementRewired,
         typename IIncrementWritten>
struct dag_deliberate_synthesis_perturber {
    dag_deliberate_synthesis_perturber(IMakeCut& make_cut, IReadCut& read_cut,
                                       IFindWireCandidates& find_wire_candidates,
                                       ICollectWireProposals& collect_wire_proposals, IRewireCut& rewire_cut,
                                       IDeduplicateRows& deduplicate_rows, ICollectCandidates& collect_candidates,
                                       IFindGain& find_gain, IAcceptMove& accept_move,
                                       ITryWriteCandidate& try_write_candidate, ICoolNode& cool_node,
                                       IIncrementRewired& increment_rewired, IIncrementWritten& increment_written,
                                       size_t cut_count = k_core_default_deliberate_cuts);
    bool perturb_synthesis(expression& model);
private:
    // The best write found so far: the cut as read, with the wires it was read with, the usages of its root to take,
    // the candidate and its gain.
    struct option {
        traced_cut traced;
        std::vector<dag_usage> usages;
        std::shared_ptr<const function_definition> candidate;
        long long gain;
        bool rewired;
    };

    // Weighs every candidate synthesized from one reading of a cut, keeping the best found so far in `best`.
    void weigh_reading(const traced_cut& traced, const std::vector<dag_usage>& usages, bool rewired,
                       std::optional<option>& best);

    IMakeCut& make_cut_;
    IReadCut& read_cut_;
    IFindWireCandidates& find_wire_candidates_;
    ICollectWireProposals& collect_wire_proposals_;
    IRewireCut& rewire_cut_;
    IDeduplicateRows& deduplicate_rows_;
    ICollectCandidates& collect_candidates_;
    IFindGain& find_gain_;
    IAcceptMove& accept_move_;
    ITryWriteCandidate& try_write_candidate_;
    ICoolNode& cool_node_;
    IIncrementRewired& increment_rewired_;
    IIncrementWritten& increment_written_;
    size_t cut_count_;
};

#define DAG_DELIBERATE_SYNTHESIS_PERTURBER_TEMPLATE                                                                   \
    template<typename IMakeCut, typename IReadCut, typename IFindWireCandidates, typename ICollectWireProposals,     \
             typename IRewireCut, typename IDeduplicateRows, typename ICollectCandidates, typename IFindGain,         \
             typename IAcceptMove, typename ITryWriteCandidate, typename ICoolNode, typename IIncrementRewired,      \
             typename IIncrementWritten>
#define DAG_DELIBERATE_SYNTHESIS_PERTURBER                                                                            \
    dag_deliberate_synthesis_perturber<IMakeCut, IReadCut, IFindWireCandidates, ICollectWireProposals, IRewireCut,   \
                                       IDeduplicateRows, ICollectCandidates, IFindGain, IAcceptMove,                \
                                       ITryWriteCandidate, ICoolNode, IIncrementRewired, IIncrementWritten>

DAG_DELIBERATE_SYNTHESIS_PERTURBER_TEMPLATE
DAG_DELIBERATE_SYNTHESIS_PERTURBER::dag_deliberate_synthesis_perturber(
    IMakeCut& make_cut, IReadCut& read_cut, IFindWireCandidates& find_wire_candidates,
    ICollectWireProposals& collect_wire_proposals, IRewireCut& rewire_cut, IDeduplicateRows& deduplicate_rows,
    ICollectCandidates& collect_candidates, IFindGain& find_gain, IAcceptMove& accept_move,
    ITryWriteCandidate& try_write_candidate, ICoolNode& cool_node, IIncrementRewired& increment_rewired,
    IIncrementWritten& increment_written, size_t cut_count)
    : make_cut_(make_cut)
    , read_cut_(read_cut)
    , find_wire_candidates_(find_wire_candidates)
    , collect_wire_proposals_(collect_wire_proposals)
    , rewire_cut_(rewire_cut)
    , deduplicate_rows_(deduplicate_rows)
    , collect_candidates_(collect_candidates)
    , find_gain_(find_gain)
    , accept_move_(accept_move)
    , try_write_candidate_(try_write_candidate)
    , cool_node_(cool_node)
    , increment_rewired_(increment_rewired)
    , increment_written_(increment_written)
    , cut_count_(cut_count) {}

DAG_DELIBERATE_SYNTHESIS_PERTURBER_TEMPLATE
bool DAG_DELIBERATE_SYNTHESIS_PERTURBER::perturb_synthesis(expression& model) {
    std::optional<option> best;
    std::vector<node_id> weighed;
    for (size_t drawn = 0; drawn < cut_count_; ++drawn) {
        const std::optional<dag_cut> made = make_cut_.make_cut(model);
        if (!made.has_value()) continue;
        weighed.push_back(made.value().cut.root);
        const traced_cut traced = read_cut_.read_cut(made.value().cut);
        weigh_reading(traced, made.value().usages, false, best);
        if (traced.rows.empty()) continue;
        const std::vector<node_id> candidates = find_wire_candidates_.find_candidates(traced);
        const wire_request request{.candidates = &candidates,
                                   .current = &traced.region.edges,
                                   .rows = &traced.rows,
                                   .reads_arguments = traced.region.reads_arguments};
        std::vector<std::vector<node_id>> tried{traced.region.edges};
        for (const std::vector<node_id>& wires : collect_wire_proposals_.collect_proposals(request)) {
            if (std::find(tried.begin(), tried.end(), wires) != tried.end()) continue;
            tried.push_back(wires);
            weigh_reading(rewire_cut_.rewire_cut(traced, wires), made.value().usages, true, best);
        }
    }
    // The other cuts are cooled before the write, which may free their roots.
    for (const node_id root : weighed)
        if (!best.has_value() || root != best.value().traced.cut.root) cool_node_.cool_node(root);
    if (!best.has_value()) return false;
    const bool changed = accept_move_.accept_move(best.value().gain)
                         && try_write_candidate_.try_write_candidate(best.value().traced, best.value().usages,
                                                                     best.value().candidate);
    if (!changed) {
        cool_node_.cool_node(best.value().traced.cut.root);
        return false;
    }
    if (best.value().rewired) {
        increment_rewired_.increment_rewired();
        increment_written_.increment_written();
    }
    return true;
}

DAG_DELIBERATE_SYNTHESIS_PERTURBER_TEMPLATE
void DAG_DELIBERATE_SYNTHESIS_PERTURBER::weigh_reading(const traced_cut& traced, const std::vector<dag_usage>& usages,
                                                       bool rewired, std::optional<option>& best) {
    const std::vector<example> rows = deduplicate_rows_.deduplicate_rows(traced.rows);
    if (rows.empty()) return;
    for (const std::shared_ptr<const function_definition>& candidate :
         collect_candidates_.collect_candidates(traced.signature, rows)) {
        const std::optional<long long> gain = find_gain_.find_gain(traced, usages, *candidate);
        if (!gain.has_value()) continue;
        if (best.has_value() && gain.value() <= best.value().gain) continue;
        best = option{.traced = traced, .usages = usages, .candidate = candidate, .gain = gain.value(),
                      .rewired = rewired};
    }
}

#undef DAG_DELIBERATE_SYNTHESIS_PERTURBER_TEMPLATE
#undef DAG_DELIBERATE_SYNTHESIS_PERTURBER

#endif
