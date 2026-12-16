#ifndef HELPER_CREATOR_HPP
#define HELPER_CREATOR_HPP

#include <cstddef>
#include <memory>
#include <optional>
#include <utility>
#include "value_objects/cut.hpp"
#include "value_objects/function_definition.hpp"
#include "value_objects/replacement.hpp"
#include "value_objects/traced_cut.hpp"

// The fewest nodes a cut must have for a helper shared with another cut to shrink the model: both cuts become calls,
// so it loses the first cut's nodes and gains two calls.
inline constexpr size_t k_core_min_shared_cut_size = 3;

// Creates a helper that two places share: draws a cut from anywhere in the model and finds, among the cuts the cut
// index keeps with as many inputs, one that gives what it gives on every row it sees. That other cut is extracted into
// a helper, and a call of the helper is written over the drawn cut, checked by the one rule; so the helper starts with
// two callers and the model loses the drawn cut's nodes but two. A drawn cut with no partner is kept in the index, to
// be some later cut's partner. Returns whether the model changed: the extraction stands even when the drawn cut is
// then refused, as it may be when the extraction spent the steps the call needed.
template<typename IMakeCut, typename IReadCut, typename IFindPartner, typename IIndexCut, typename ITryExtractCut,
         typename IFitCandidate, typename IReplaceCut, typename IMakeName>
struct helper_creator {
    helper_creator(IMakeCut& make_cut, IReadCut& read_cut, IFindPartner& find_partner, IIndexCut& index_cut,
                   ITryExtractCut& try_extract_cut, IFitCandidate& fit_candidate, IReplaceCut& replace_cut,
                   IMakeName& make_name);
    bool try_create_helper(expression& model);
private:
    IMakeCut& make_cut_;
    IReadCut& read_cut_;
    IFindPartner& find_partner_;
    IIndexCut& index_cut_;
    ITryExtractCut& try_extract_cut_;
    IFitCandidate& fit_candidate_;
    IReplaceCut& replace_cut_;
    IMakeName& make_name_;
};

#define HELPER_CREATOR_TEMPLATE                                                                                    \
    template<typename IMakeCut, typename IReadCut, typename IFindPartner, typename IIndexCut,                      \
             typename ITryExtractCut, typename IFitCandidate, typename IReplaceCut, typename IMakeName>
#define HELPER_CREATOR                                                                                             \
    helper_creator<IMakeCut, IReadCut, IFindPartner, IIndexCut, ITryExtractCut, IFitCandidate, IReplaceCut,        \
                   IMakeName>

HELPER_CREATOR_TEMPLATE
HELPER_CREATOR::helper_creator(IMakeCut& make_cut, IReadCut& read_cut, IFindPartner& find_partner,
                               IIndexCut& index_cut, ITryExtractCut& try_extract_cut, IFitCandidate& fit_candidate,
                               IReplaceCut& replace_cut, IMakeName& make_name)
    : make_cut_(make_cut)
    , read_cut_(read_cut)
    , find_partner_(find_partner)
    , index_cut_(index_cut)
    , try_extract_cut_(try_extract_cut)
    , fit_candidate_(fit_candidate)
    , replace_cut_(replace_cut)
    , make_name_(make_name) {}

HELPER_CREATOR_TEMPLATE
bool HELPER_CREATOR::try_create_helper(expression& model) {
    const std::optional<cut> drawn = make_cut_.make_cut(model);
    if (!drawn.has_value()) return false;
    const traced_cut traced = read_cut_.read_cut(drawn.value());
    const bool too_small = traced.region.interior.size() < k_core_min_shared_cut_size;
    if (too_small || traced.rows.empty()) return false;
    const std::optional<cut> found = find_partner_.find_partner(traced);
    if (!found.has_value()) {
        index_cut_.index_cut(traced.signature.parameter_count, drawn.value());
        return false;
    }
    const std::shared_ptr<const function_definition> helper =
        try_extract_cut_.try_extract_cut(found.value(), make_name_.make_name());
    if (helper == nullptr) return false;
    std::optional<replacement> fitted = fit_candidate_.fit_candidate(read_cut_.read_cut(drawn.value()), helper);
    if (fitted.has_value()) replace_cut_.replace_cut(std::move(fitted.value()));
    return true;
}

#undef HELPER_CREATOR_TEMPLATE
#undef HELPER_CREATOR

#endif
