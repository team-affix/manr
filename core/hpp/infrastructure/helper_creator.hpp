#ifndef HELPER_CREATOR_HPP
#define HELPER_CREATOR_HPP

#include <cstddef>
#include <memory>
#include <optional>
#include "value_objects/copied_cut.hpp"
#include "value_objects/cut.hpp"
#include "value_objects/fingerprint.hpp"
#include "value_objects/function_definition.hpp"
#include "value_objects/partner.hpp"
#include "value_objects/traced_cut.hpp"

// The fewest nodes a cut must have for a helper shared with another cut to shrink the model: both cuts become calls,
// so it loses the first cut's nodes and gains two calls.
inline constexpr size_t k_core_min_shared_cut_size = 3;

// Creates a helper that two places share: draws a cut from anywhere in the model, finds its fingerprint from a copy,
// and looks in the cut index for another cut that does the same, in any order of inputs. That other cut is extracted
// into a helper, and a call of the helper, wired as the two fingerprints' orders say, is written over the first cut,
// checked by the one rule; so the helper starts with two callers and the model loses the first cut's nodes but two.
// A cut with no partner is kept in the index, to be some later cut's partner. Returns whether the model changed: the
// extraction stands even when the first cut is then refused, as it may be when the extraction spent the steps the
// call needed.
template<typename IMakeCut, typename IReadCut, typename ICopyCut, typename IFindFingerprint, typename IFindPartner,
         typename IIndexCut, typename ITryExtractCut, typename IMakeWiredCall, typename ITryWriteCandidate,
         typename IMakeName>
struct helper_creator {
    helper_creator(IMakeCut& make_cut, IReadCut& read_cut, ICopyCut& copy_cut, IFindFingerprint& find_fingerprint,
                   IFindPartner& find_partner, IIndexCut& index_cut, ITryExtractCut& try_extract_cut,
                   IMakeWiredCall& make_wired_call, ITryWriteCandidate& try_write_candidate, IMakeName& make_name);
    bool try_create_helper(expression& model);
private:
    IMakeCut& make_cut_;
    IReadCut& read_cut_;
    ICopyCut& copy_cut_;
    IFindFingerprint& find_fingerprint_;
    IFindPartner& find_partner_;
    IIndexCut& index_cut_;
    ITryExtractCut& try_extract_cut_;
    IMakeWiredCall& make_wired_call_;
    ITryWriteCandidate& try_write_candidate_;
    IMakeName& make_name_;
};

#define HELPER_CREATOR_TEMPLATE                                                                                    \
    template<typename IMakeCut, typename IReadCut, typename ICopyCut, typename IFindFingerprint,                   \
             typename IFindPartner, typename IIndexCut, typename ITryExtractCut, typename IMakeWiredCall,          \
             typename ITryWriteCandidate, typename IMakeName>
#define HELPER_CREATOR                                                                                             \
    helper_creator<IMakeCut, IReadCut, ICopyCut, IFindFingerprint, IFindPartner, IIndexCut, ITryExtractCut,        \
                   IMakeWiredCall, ITryWriteCandidate, IMakeName>

HELPER_CREATOR_TEMPLATE
HELPER_CREATOR::helper_creator(IMakeCut& make_cut, IReadCut& read_cut, ICopyCut& copy_cut,
                               IFindFingerprint& find_fingerprint, IFindPartner& find_partner, IIndexCut& index_cut,
                               ITryExtractCut& try_extract_cut, IMakeWiredCall& make_wired_call,
                               ITryWriteCandidate& try_write_candidate, IMakeName& make_name)
    : make_cut_(make_cut)
    , read_cut_(read_cut)
    , copy_cut_(copy_cut)
    , find_fingerprint_(find_fingerprint)
    , find_partner_(find_partner)
    , index_cut_(index_cut)
    , try_extract_cut_(try_extract_cut)
    , make_wired_call_(make_wired_call)
    , try_write_candidate_(try_write_candidate)
    , make_name_(make_name) {}

HELPER_CREATOR_TEMPLATE
bool HELPER_CREATOR::try_create_helper(expression& model) {
    const std::optional<cut> first = make_cut_.make_cut(model);
    if (!first.has_value()) return false;
    const traced_cut traced = read_cut_.read_cut(first.value());
    const bool too_small = traced.region.interior.size() < k_core_min_shared_cut_size;
    if (too_small || traced.rows.empty()) return false;
    const copied_cut copy = copy_cut_.copy_cut(first.value(), traced.region, traced.signature, make_name_.make_name());
    const std::optional<fingerprint> print = find_fingerprint_.find_fingerprint(*copy.helper);
    if (!print.has_value()) return false;
    const std::optional<partner> found = find_partner_.find_partner(traced, print.value());
    if (!found.has_value()) {
        index_cut_.index_cut(print.value(), first.value());
        return false;
    }
    const std::shared_ptr<const function_definition> helper =
        try_extract_cut_.try_extract_cut(found.value().cut, make_name_.make_name());
    if (helper == nullptr) return false;
    const std::shared_ptr<const function_definition> call =
        make_wired_call_.make_wired_call(helper, found.value().wiring, traced.signature.parameter_count);
    try_write_candidate_.try_write_candidate(read_cut_.read_cut(first.value()), call);
    return true;
}

#undef HELPER_CREATOR_TEMPLATE
#undef HELPER_CREATOR

#endif
