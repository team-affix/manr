#ifndef PARTNER_FINDER_HPP
#define PARTNER_FINDER_HPP

#include <cstddef>
#include <optional>
#include <unordered_set>
#include <utility>
#include <vector>
#include "value_objects/copied_cut.hpp"
#include "value_objects/cut.hpp"
#include "value_objects/cut_region.hpp"
#include "value_objects/fingerprint.hpp"
#include "value_objects/function_signature.hpp"
#include "value_objects/node_id.hpp"
#include "value_objects/partner.hpp"
#include "value_objects/traced_cut.hpp"

// Finds a cut that does what a traced cut does, among the cuts the cut index keeps under the traced cut's fingerprint
// table, and how to wire it there: each of its inputs the traced cut's input at the same place of the two orders, an
// input it ignores the first. A kept cut is checked as it is now, by copying it, touching nothing, and finding its
// fingerprint again; one that has left the model or no longer has the table is dropped from the index, and the one
// found is taken out of it. Two cuts that overlap, or where either's root is the other's input, are never paired.
template<typename IGetCuts, typename ISetCuts, typename IHasNode, typename IFindRegion, typename IFindSignature,
         typename ICopyCut, typename IFindFingerprint, typename IMakeName>
struct partner_finder {
    partner_finder(IGetCuts& get_cuts, ISetCuts& set_cuts, IHasNode& has_node, IFindRegion& find_region,
                   IFindSignature& find_signature, ICopyCut& copy_cut, IFindFingerprint& find_fingerprint,
                   IMakeName& make_name);
    std::optional<partner> find_partner(const traced_cut& first, const fingerprint& print);
private:
    static bool overlap(const traced_cut& first, const cut& kept, const cut_region& region);

    IGetCuts& get_cuts_;
    ISetCuts& set_cuts_;
    IHasNode& has_node_;
    IFindRegion& find_region_;
    IFindSignature& find_signature_;
    ICopyCut& copy_cut_;
    IFindFingerprint& find_fingerprint_;
    IMakeName& make_name_;
};

#define PARTNER_FINDER_TEMPLATE                                                                                    \
    template<typename IGetCuts, typename ISetCuts, typename IHasNode, typename IFindRegion, typename IFindSignature, \
             typename ICopyCut, typename IFindFingerprint, typename IMakeName>
#define PARTNER_FINDER                                                                                             \
    partner_finder<IGetCuts, ISetCuts, IHasNode, IFindRegion, IFindSignature, ICopyCut, IFindFingerprint, IMakeName>

PARTNER_FINDER_TEMPLATE
PARTNER_FINDER::partner_finder(IGetCuts& get_cuts, ISetCuts& set_cuts, IHasNode& has_node, IFindRegion& find_region,
                               IFindSignature& find_signature, ICopyCut& copy_cut,
                               IFindFingerprint& find_fingerprint, IMakeName& make_name)
    : get_cuts_(get_cuts)
    , set_cuts_(set_cuts)
    , has_node_(has_node)
    , find_region_(find_region)
    , find_signature_(find_signature)
    , copy_cut_(copy_cut)
    , find_fingerprint_(find_fingerprint)
    , make_name_(make_name) {}

PARTNER_FINDER_TEMPLATE
std::optional<partner> PARTNER_FINDER::find_partner(const traced_cut& first, const fingerprint& print) {
    std::vector<cut> kept;
    std::optional<partner> found;
    for (const cut& indexed : get_cuts_.get_cuts(print.table)) {
        if (found.has_value()) {
            kept.push_back(indexed);
            continue;
        }
        bool listed = has_node_.has_node(indexed.root);
        for (const node_id edge : indexed.frontier)
            listed = listed && has_node_.has_node(edge);
        if (!listed) continue;
        const cut_region region = find_region_.find_region(indexed);
        if (overlap(first, indexed, region)) {
            kept.push_back(indexed);
            continue;
        }
        const function_signature signature = find_signature_.find_signature(indexed, region);
        const copied_cut copy = copy_cut_.copy_cut(indexed, region, signature, make_name_.make_name());
        const std::optional<fingerprint> now = find_fingerprint_.find_fingerprint(*copy.helper);
        if (!now.has_value() || now.value().table != print.table) continue;
        std::vector<size_t> wiring(signature.parameter_count, 0);
        for (size_t position = 0; position < print.order.size(); ++position)
            wiring[now.value().order[position]] = print.order[position];
        found = partner{.cut = indexed, .wiring = std::move(wiring)};
    }
    set_cuts_.set_cuts(print.table, std::move(kept));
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

#undef PARTNER_FINDER_TEMPLATE
#undef PARTNER_FINDER

#endif
