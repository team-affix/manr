#ifndef PARTNER_FINDER_HPP
#define PARTNER_FINDER_HPP

#include <cstddef>
#include <deque>
#include <limits>
#include <memory>
#include <optional>
#include <unordered_set>
#include <utility>
#include <vector>
#include "value_objects/copied_cut.hpp"
#include "value_objects/cut.hpp"
#include "value_objects/cut_region.hpp"
#include "value_objects/cut_row.hpp"
#include "value_objects/evaluation.hpp"
#include "value_objects/evaluation_failure.hpp"
#include "value_objects/function_definition.hpp"
#include "value_objects/function_signature.hpp"
#include "value_objects/node_id.hpp"
#include "value_objects/traced_cut.hpp"

// Finds a cut that gives what a traced cut gives on every row it sees, among the cuts the cut index keeps with as
// many inputs: each kept cut is copied as it is now, touching nothing, then the rows are gone through one by one,
// each dropping the copies whose call on its inputs disagrees with its output, until none are left or the rows run
// out. A kept cut that has left the model, or no longer takes as many inputs, is dropped from the index, and the one
// found is taken out of it. Two cuts that overlap, or where either's root is the other's input, are never paired.
template<typename IGetCuts, typename ISetCuts, typename IHasNode, typename IFindRegion, typename IFindSignature,
         typename ICopyCut, typename IMakeName>
struct partner_finder {
    partner_finder(IGetCuts& get_cuts, ISetCuts& set_cuts, IHasNode& has_node, IFindRegion& find_region,
                   IFindSignature& find_signature, ICopyCut& copy_cut, IMakeName& make_name);
    std::optional<cut> find_partner(const traced_cut& first);
private:
    using candidate_t = std::pair<cut, std::shared_ptr<const function_definition>>;

    static bool overlap(const traced_cut& first, const cut& kept, const cut_region& region);
    static bool agree(const function_definition& copy, const cut_row& row);

    IGetCuts& get_cuts_;
    ISetCuts& set_cuts_;
    IHasNode& has_node_;
    IFindRegion& find_region_;
    IFindSignature& find_signature_;
    ICopyCut& copy_cut_;
    IMakeName& make_name_;
};

#define PARTNER_FINDER_TEMPLATE                                                                                    \
    template<typename IGetCuts, typename ISetCuts, typename IHasNode, typename IFindRegion, typename IFindSignature, \
             typename ICopyCut, typename IMakeName>
#define PARTNER_FINDER                                                                                             \
    partner_finder<IGetCuts, ISetCuts, IHasNode, IFindRegion, IFindSignature, ICopyCut, IMakeName>

PARTNER_FINDER_TEMPLATE
PARTNER_FINDER::partner_finder(IGetCuts& get_cuts, ISetCuts& set_cuts, IHasNode& has_node, IFindRegion& find_region,
                               IFindSignature& find_signature, ICopyCut& copy_cut, IMakeName& make_name)
    : get_cuts_(get_cuts)
    , set_cuts_(set_cuts)
    , has_node_(has_node)
    , find_region_(find_region)
    , find_signature_(find_signature)
    , copy_cut_(copy_cut)
    , make_name_(make_name) {}

PARTNER_FINDER_TEMPLATE
std::optional<cut> PARTNER_FINDER::find_partner(const traced_cut& first) {
    const size_t input_count = first.signature.parameter_count;
    std::deque<cut> kept;
    std::vector<candidate_t> candidates;
    for (const cut& indexed : get_cuts_.get_cuts(input_count)) {
        bool listed = has_node_.has_node(indexed.root);
        for (const node_id edge : indexed.frontier)
            listed = listed && has_node_.has_node(edge);
        if (!listed) continue;
        const cut_region region = find_region_.find_region(indexed);
        const function_signature signature = find_signature_.find_signature(indexed, region);
        if (signature != first.signature) continue;
        kept.push_back(indexed);
        if (overlap(first, indexed, region)) continue;
        candidates.emplace_back(indexed, copy_cut_.copy_cut(indexed, region, signature, make_name_.make_name()).helper);
    }
    for (const cut_row& row : first.rows) {
        if (candidates.empty()) break;
        std::vector<candidate_t> agreeing;
        for (candidate_t& candidate : candidates)
            if (agree(*candidate.second, row)) agreeing.push_back(std::move(candidate));
        candidates = std::move(agreeing);
    }
    std::optional<cut> found;
    if (!candidates.empty()) {
        found = candidates.front().first;
        std::erase(kept, found.value());
    }
    set_cuts_.set_cuts(input_count, std::move(kept));
    return found;
}

// Whether two cuts share a node, or either's root is an input of the other, which writing the one would replace.
PARTNER_FINDER_TEMPLATE
bool PARTNER_FINDER::overlap(const traced_cut& first, const cut& kept, const cut_region& region) {
    const std::unordered_set<node_id> first_nodes(first.region.interior.begin(), first.region.interior.end());
    for (const node_id inside : region.interior)
        if (first_nodes.contains(inside)) return true;
    for (const node_id edge : region.edges)
        if (edge == first.cut.root) return true;
    for (const node_id edge : first.region.edges)
        if (edge == kept.root) return true;
    return false;
}

// Whether a copy, called on a row's inputs into scratch, gives the row's output.
PARTNER_FINDER_TEMPLATE
bool PARTNER_FINDER::agree(const function_definition& copy, const cut_row& row) {
    record scratch{.output = false, .steps = 0, .evaluations = {}};
    size_t remaining_steps = std::numeric_limits<size_t>::max();
    try {
        return copy.callable(scratch, remaining_steps, row.example.inputs) == row.example.output;
    } catch (const evaluation_failure&) {
        return false;
    }
}

#undef PARTNER_FINDER_TEMPLATE
#undef PARTNER_FINDER

#endif
