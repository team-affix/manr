#ifndef DAG_PARTNER_FINDER_HPP
#define DAG_PARTNER_FINDER_HPP

#include <algorithm>
#include <cstddef>
#include <deque>
#include <limits>
#include <map>
#include <memory>
#include <optional>
#include <unordered_set>
#include <utility>
#include <variant>
#include <vector>
#include "infrastructure/dag_node_walker.hpp"
#include "value_objects/copied_cut.hpp"
#include "value_objects/cut.hpp"
#include "value_objects/cut_region.hpp"
#include "value_objects/cut_row.hpp"
#include "value_objects/evaluation.hpp"
#include "value_objects/evaluation_failure.hpp"
#include "value_objects/function_definition.hpp"
#include "value_objects/function_signature.hpp"
#include "value_objects/node.hpp"
#include "value_objects/node_id.hpp"
#include "value_objects/traced_cut.hpp"
#include "value_objects/wired_cut.hpp"

// How many data rows of a cut row a copy is tried on first.
inline constexpr size_t k_core_default_sample_rows = 64;

// Finds a cut of shared syntax and a wiring that give what a traced cut gives on every row it sees, among the entries
// the cut index keeps with as many inputs: each kept cut is copied once as it is now, touching nothing, then the cut
// rows are gone through one by one, each dropping the entries whose copy, called on the cut row's inputs as its wiring
// hands them, disagrees with the cut row's output on some row, until none are left or the cut rows run out. A kept cut
// that has left the model, whose frontier is no longer all under its root (its root keeps its ID while its children
// change), or that no longer takes as many inputs, is dropped from the index with all its entries, and so is the one
// found. Two cuts overlap if they share a node other than a leaf, which every cut may share. A cut row with more data
// rows than `sample_rows` is first tried on its first `sample_rows` data rows alone, so that a copy wrong there, as
// nearly every wrongly wired one is, is dropped without being called on all of them.
template<typename IGetCuts, typename ISetCuts, typename IHasNode, typename IWalkNodes, typename IFindRegion,
         typename IFindSignature,
         typename ICopyCut, typename IMakeName>
struct dag_partner_finder {
    dag_partner_finder(IGetCuts& get_cuts, ISetCuts& set_cuts, IHasNode& has_node, IWalkNodes& walk_nodes,
                       IFindRegion& find_region,
                       IFindSignature& find_signature, ICopyCut& copy_cut, IMakeName& make_name,
                       size_t sample_rows = k_core_default_sample_rows);
    std::optional<wired_cut> find_partner(const traced_cut& first);
private:
    using copy_t = std::shared_ptr<const function_definition>;
    // For each kept cut looked at: whether it stays in the index, and its copy if it is tried.
    using looked_t = std::map<cut, std::pair<bool, copy_t>>;
    using candidate_t = std::pair<const wired_cut*, copy_t>;

    std::pair<bool, copy_t> look_at(const traced_cut& first, const cut& kept);
    static bool overlap(const traced_cut& first, const cut& kept, const cut_region& region);
    static bool agree(const function_definition& copy, const std::vector<size_t>& wiring, const cut_row& row);
    static cut_row sample_row(const cut_row& row, size_t sample_rows);

    IGetCuts& get_cuts_;
    ISetCuts& set_cuts_;
    IHasNode& has_node_;
    IWalkNodes& walk_nodes_;
    IFindRegion& find_region_;
    IFindSignature& find_signature_;
    ICopyCut& copy_cut_;
    IMakeName& make_name_;
    size_t sample_rows_;
};

#define DAG_PARTNER_FINDER_TEMPLATE                                                                                  \
    template<typename IGetCuts, typename ISetCuts, typename IHasNode, typename IWalkNodes, typename IFindRegion,     \
             typename IFindSignature, typename ICopyCut, typename IMakeName>
#define DAG_PARTNER_FINDER                                                                                           \
    dag_partner_finder<IGetCuts, ISetCuts, IHasNode, IWalkNodes, IFindRegion, IFindSignature, ICopyCut, IMakeName>

DAG_PARTNER_FINDER_TEMPLATE
DAG_PARTNER_FINDER::dag_partner_finder(IGetCuts& get_cuts, ISetCuts& set_cuts, IHasNode& has_node,
                                       IWalkNodes& walk_nodes, IFindRegion& find_region,
                                       IFindSignature& find_signature, ICopyCut& copy_cut, IMakeName& make_name,
                                       size_t sample_rows)
    : get_cuts_(get_cuts)
    , set_cuts_(set_cuts)
    , has_node_(has_node)
    , walk_nodes_(walk_nodes)
    , find_region_(find_region)
    , find_signature_(find_signature)
    , copy_cut_(copy_cut)
    , make_name_(make_name)
    , sample_rows_(sample_rows) {}

DAG_PARTNER_FINDER_TEMPLATE
std::optional<wired_cut> DAG_PARTNER_FINDER::find_partner(const traced_cut& first) {
    const size_t input_count = first.signature.parameter_count;
    const std::deque<wired_cut> entries = get_cuts_.get_cuts(input_count);
    looked_t looked;
    std::vector<candidate_t> candidates;
    for (const wired_cut& entry : entries) {
        looked_t::iterator known = looked.find(entry.cut);
        if (known == looked.end()) known = looked.emplace(entry.cut, look_at(first, entry.cut)).first;
        if (known->second.second != nullptr) candidates.emplace_back(&entry, known->second.second);
    }
    for (const cut_row& row : first.rows) {
        if (candidates.empty()) break;
        const bool sampling = row.seen.inputs.row_count > sample_rows_;
        const cut_row sampled = sample_row(row, std::min(sample_rows_, row.seen.inputs.row_count));
        std::vector<candidate_t> agreeing;
        for (const candidate_t& candidate : candidates) {
            if (sampling && !agree(*candidate.second, candidate.first->wiring, sampled)) continue;
            if (agree(*candidate.second, candidate.first->wiring, row)) agreeing.push_back(candidate);
        }
        candidates = std::move(agreeing);
    }
    std::optional<wired_cut> found;
    if (!candidates.empty()) found = *candidates.front().first;
    std::deque<wired_cut> kept;
    for (const wired_cut& entry : entries) {
        const bool taken = found.has_value() && entry.cut == found.value().cut;
        if (taken || !looked.at(entry.cut).first) continue;
        kept.push_back(entry);
    }
    set_cuts_.set_cuts(input_count, std::move(kept));
    return found;
}

// Whether a kept cut stays in the index (it is still in the model, its frontier is all under its root, and it takes as
// many inputs), and, if it may be paired with the traced cut (it does not overlap it), a copy of it to try.
DAG_PARTNER_FINDER_TEMPLATE
std::pair<bool, typename DAG_PARTNER_FINDER::copy_t> DAG_PARTNER_FINDER::look_at(const traced_cut& first,
                                                                                 const cut& kept) {
    bool listed = has_node_.has_node(kept.root);
    for (const node_id edge : kept.frontier)
        listed = listed && has_node_.has_node(edge);
    if (!listed) return {false, nullptr};
    const std::unordered_set<node_id> frontier(kept.frontier.begin(), kept.frontier.end());
    const bool under_root =
        walk_nodes_.walk_nodes(*kept.expression, kept.root, frontier, k_core_default_walk_limit).stopped.size() ==
        kept.frontier.size();
    if (!under_root) return {false, nullptr};
    const cut_region region = find_region_.find_region(kept);
    const function_signature signature = find_signature_.find_signature(kept, region);
    if (signature != first.signature) return {false, nullptr};
    if (overlap(first, kept, region)) return {true, nullptr};
    return {true, copy_cut_.copy_cut(kept, region, signature, make_name_.make_name()).helper};
}

// Whether two cuts share a node other than a leaf, or either's root is an input of the other, which writing the one
// would replace.
DAG_PARTNER_FINDER_TEMPLATE
bool DAG_PARTNER_FINDER::overlap(const traced_cut& first, const cut& kept, const cut_region& region) {
    const std::unordered_set<node_id> first_nodes(first.region.interior.begin(), first.region.interior.end());
    for (const node_id inside : region.interior) {
        const node::call* const call = std::get_if<node::call>(&kept.expression->nodes.at(inside).content);
        const bool leaf = call == nullptr || call->children.empty();
        if (!leaf && first_nodes.contains(inside)) return true;
    }
    for (const node_id edge : region.edges)
        if (edge == first.cut.root) return true;
    for (const node_id edge : first.region.edges)
        if (edge == kept.root) return true;
    return false;
}

// Whether a copy, called into scratch on a cut row's input columns as the wiring hands them, gives its output on
// every row.
DAG_PARTNER_FINDER_TEMPLATE
bool DAG_PARTNER_FINDER::agree(const function_definition& copy, const std::vector<size_t>& wiring, const cut_row& row) {
    columns arguments{.row_count = row.seen.inputs.row_count, .bits = {}};
    for (const size_t input : wiring)
        arguments.bits.push_back(row.seen.inputs.bits[input]);
    record scratch{.outputs = {}, .steps = 0, .evaluations = {}};
    size_t remaining_steps = std::numeric_limits<size_t>::max();
    try {
        return copy.callable(scratch, remaining_steps, arguments) == row.seen.output;
    } catch (const evaluation_failure&) {
        return false;
    }
}

// The first `sample_rows` data rows of a cut row: its input columns and output cut short, all else as it is.
DAG_PARTNER_FINDER_TEMPLATE
cut_row DAG_PARTNER_FINDER::sample_row(const cut_row& row, size_t sample_rows) {
    const std::ptrdiff_t end = static_cast<std::ptrdiff_t>(sample_rows);
    columns inputs{.row_count = sample_rows, .bits = {}};
    for (const std::vector<bool>& column : row.seen.inputs.bits)
        inputs.bits.emplace_back(column.begin(), column.begin() + end);
    std::vector<bool> output(row.seen.output.begin(), row.seen.output.begin() + end);
    return cut_row{.evaluation = row.evaluation,
                   .trace_record = row.trace_record,
                   .seen = example_columns{.inputs = std::move(inputs), .output = std::move(output)},
                   .interior_steps = row.interior_steps};
}

#undef DAG_PARTNER_FINDER_TEMPLATE
#undef DAG_PARTNER_FINDER

#endif
