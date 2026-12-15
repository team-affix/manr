#ifndef HELPER_CREATOR_HPP
#define HELPER_CREATOR_HPP

#include <cstddef>
#include <memory>
#include <optional>
#include <unordered_set>
#include <utility>
#include "value_objects/copied_cut.hpp"
#include "value_objects/cut.hpp"
#include "value_objects/cut_region.hpp"
#include "value_objects/function_definition.hpp"
#include "value_objects/function_signature.hpp"
#include "value_objects/node_id.hpp"
#include "value_objects/replacement.hpp"
#include "value_objects/traced_cut.hpp"

// How many other cuts one helper creation may try against the first, unless the caller says otherwise.
inline constexpr size_t k_core_default_partner_draws = 16;

// The fewest nodes a cut must have for a helper shared with another cut to shrink the model: both cuts become calls,
// so it loses the first cut's nodes and gains two calls.
inline constexpr size_t k_core_min_shared_cut_size = 3;

// Creates a helper that two places share: draws a cut, then other cuts with as many inputs, each from anywhere in the
// model, until one whose syntax, called on every input the first cut sees, gives what the first cut gives (the one
// rule), tried on a copy so nothing is written until one fits. That other cut is then extracted into a helper, and a
// call to the helper replaces the first cut, so the helper starts with two callers and the model loses the first
// cut's nodes but two. Two cuts that overlap, or where either's root is the other's input, are never paired. Returns
// whether the model changed: the extraction stands even when the first cut is then refused, as it may be when the
// extraction spent the steps the call needed.
template<typename IMakeCut, typename IReadCut, typename IFindRegion, typename IFindSignature, typename ICopyCut,
         typename IFitCandidate, typename ITryExtractCut, typename IReplaceCut, typename IMakeName>
struct helper_creator {
    helper_creator(IMakeCut& make_cut, IReadCut& read_cut, IFindRegion& find_region, IFindSignature& find_signature,
                   ICopyCut& copy_cut, IFitCandidate& fit_candidate, ITryExtractCut& try_extract_cut,
                   IReplaceCut& replace_cut, IMakeName& make_name,
                   size_t partner_draws = k_core_default_partner_draws);
    bool try_create_helper(expression& model);
private:
    static bool overlap(const traced_cut& first, const cut& partner, const cut_region& region);

    IMakeCut& make_cut_;
    IReadCut& read_cut_;
    IFindRegion& find_region_;
    IFindSignature& find_signature_;
    ICopyCut& copy_cut_;
    IFitCandidate& fit_candidate_;
    ITryExtractCut& try_extract_cut_;
    IReplaceCut& replace_cut_;
    IMakeName& make_name_;
    size_t partner_draws_;
};

#define HELPER_CREATOR_TEMPLATE                                                                                    \
    template<typename IMakeCut, typename IReadCut, typename IFindRegion, typename IFindSignature, typename ICopyCut, \
             typename IFitCandidate, typename ITryExtractCut, typename IReplaceCut, typename IMakeName>
#define HELPER_CREATOR                                                                                             \
    helper_creator<IMakeCut, IReadCut, IFindRegion, IFindSignature, ICopyCut, IFitCandidate, ITryExtractCut,       \
                   IReplaceCut, IMakeName>

HELPER_CREATOR_TEMPLATE
HELPER_CREATOR::helper_creator(IMakeCut& make_cut, IReadCut& read_cut, IFindRegion& find_region,
                               IFindSignature& find_signature, ICopyCut& copy_cut, IFitCandidate& fit_candidate,
                               ITryExtractCut& try_extract_cut, IReplaceCut& replace_cut, IMakeName& make_name,
                               size_t partner_draws)
    : make_cut_(make_cut)
    , read_cut_(read_cut)
    , find_region_(find_region)
    , find_signature_(find_signature)
    , copy_cut_(copy_cut)
    , fit_candidate_(fit_candidate)
    , try_extract_cut_(try_extract_cut)
    , replace_cut_(replace_cut)
    , make_name_(make_name)
    , partner_draws_(partner_draws) {}

HELPER_CREATOR_TEMPLATE
bool HELPER_CREATOR::try_create_helper(expression& model) {
    const std::optional<cut> first = make_cut_.make_cut(model);
    if (!first.has_value()) return false;
    const traced_cut traced = read_cut_.read_cut(first.value());
    const bool too_small = traced.region.interior.size() < k_core_min_shared_cut_size;
    if (too_small || traced.rows.empty()) return false;
    for (size_t drawn = 0; drawn < partner_draws_; ++drawn) {
        const std::optional<cut> partner = make_cut_.make_cut(model);
        if (!partner.has_value()) continue;
        const cut_region region = find_region_.find_region(partner.value());
        const function_signature signature = find_signature_.find_signature(partner.value(), region);
        if (signature != traced.signature || overlap(traced, partner.value(), region)) continue;
        const copied_cut copy = copy_cut_.copy_cut(partner.value(), region, signature, make_name_.make_name());
        if (!fit_candidate_.fit_candidate(traced, copy.helper).has_value()) continue;
        const std::shared_ptr<const function_definition> helper =
            try_extract_cut_.try_extract_cut(partner.value(), make_name_.make_name());
        if (helper == nullptr) return false;
        std::optional<replacement> fitted = fit_candidate_.fit_candidate(read_cut_.read_cut(first.value()), helper);
        if (fitted.has_value()) replace_cut_.replace_cut(std::move(fitted.value()));
        return true;
    }
    return false;
}

// Whether two cuts share a node, or either's root is an input of the other, which writing the one would replace.
HELPER_CREATOR_TEMPLATE
bool HELPER_CREATOR::overlap(const traced_cut& first, const cut& partner, const cut_region& region) {
    const std::unordered_set<node_id> first_nodes(first.region.interior.begin(), first.region.interior.end());
    for (const node_id inside : region.interior)
        if (first_nodes.contains(inside)) return true;
    for (const node_id edge : region.edges)
        if (edge == first.cut.root) return true;
    for (const node_id edge : first.region.edges)
        if (edge == partner.root) return true;
    return false;
}

#undef HELPER_CREATOR_TEMPLATE
#undef HELPER_CREATOR

#endif
