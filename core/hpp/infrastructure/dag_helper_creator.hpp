#ifndef DAG_HELPER_CREATOR_HPP
#define DAG_HELPER_CREATOR_HPP

#include <memory>
#include <optional>
#include "infrastructure/helper_creator.hpp"
#include "value_objects/dag_cut.hpp"
#include "value_objects/function_definition.hpp"
#include "value_objects/traced_cut.hpp"
#include "value_objects/wired_cut.hpp"

// Creates a helper that two places of shared syntax share: draws a cut from anywhere in the model, with the usages of
// its root to take, and finds, among the cuts the cut index keeps with as many inputs, one that, wired some way, gives
// what it gives on every row it sees. That other cut is extracted into a helper, and a call of the helper, so wired, is
// written in place of the drawn cut's chosen usages, checked by the one rule; so the helper starts with two callers. A
// drawn cut with no partner is kept in the index, to be some later cut's partner. The two cuts share no node but
// leaves, and neither's root is an input of the other, so the extraction leaves the drawn cut and its usages as they
// were. Returns whether the model changed: the extraction stands even when the drawn cut is then refused, as it may be
// when the extraction spent the steps the call needed.
template<typename IMakeCut, typename IReadCut, typename IFindPartner, typename IIndexCut, typename ITryExtractCut,
         typename IMakeWiredCall, typename ITryWriteCandidate, typename IMakeName>
struct dag_helper_creator {
    dag_helper_creator(IMakeCut& make_cut, IReadCut& read_cut, IFindPartner& find_partner, IIndexCut& index_cut,
                       ITryExtractCut& try_extract_cut, IMakeWiredCall& make_wired_call,
                       ITryWriteCandidate& try_write_candidate, IMakeName& make_name);
    bool try_create_helper(expression& model);
private:
    IMakeCut& make_cut_;
    IReadCut& read_cut_;
    IFindPartner& find_partner_;
    IIndexCut& index_cut_;
    ITryExtractCut& try_extract_cut_;
    IMakeWiredCall& make_wired_call_;
    ITryWriteCandidate& try_write_candidate_;
    IMakeName& make_name_;
};

#define DAG_HELPER_CREATOR_TEMPLATE                                                                                  \
    template<typename IMakeCut, typename IReadCut, typename IFindPartner, typename IIndexCut,                        \
             typename ITryExtractCut, typename IMakeWiredCall, typename ITryWriteCandidate, typename IMakeName>
#define DAG_HELPER_CREATOR                                                                                           \
    dag_helper_creator<IMakeCut, IReadCut, IFindPartner, IIndexCut, ITryExtractCut, IMakeWiredCall,                  \
                       ITryWriteCandidate, IMakeName>

DAG_HELPER_CREATOR_TEMPLATE
DAG_HELPER_CREATOR::dag_helper_creator(IMakeCut& make_cut, IReadCut& read_cut, IFindPartner& find_partner,
                                       IIndexCut& index_cut, ITryExtractCut& try_extract_cut,
                                       IMakeWiredCall& make_wired_call, ITryWriteCandidate& try_write_candidate,
                                       IMakeName& make_name)
    : make_cut_(make_cut)
    , read_cut_(read_cut)
    , find_partner_(find_partner)
    , index_cut_(index_cut)
    , try_extract_cut_(try_extract_cut)
    , make_wired_call_(make_wired_call)
    , try_write_candidate_(try_write_candidate)
    , make_name_(make_name) {}

DAG_HELPER_CREATOR_TEMPLATE
bool DAG_HELPER_CREATOR::try_create_helper(expression& model) {
    const std::optional<dag_cut> drawn = make_cut_.make_cut(model);
    if (!drawn.has_value()) return false;
    const traced_cut traced = read_cut_.read_cut(drawn.value().cut);
    const bool too_small = traced.region.interior.size() < k_core_min_shared_cut_size;
    if (too_small || traced.rows.empty()) return false;
    const std::optional<wired_cut> found = find_partner_.find_partner(traced);
    if (!found.has_value()) {
        index_cut_.index_cut(traced.signature.parameter_count, drawn.value().cut);
        return false;
    }
    const std::shared_ptr<const function_definition> helper =
        try_extract_cut_.try_extract_cut(found.value().cut, make_name_.make_name());
    if (helper == nullptr) return false;
    const std::shared_ptr<const function_definition> call =
        make_wired_call_.make_wired_call(helper, found.value().wiring, traced.signature.parameter_count);
    try_write_candidate_.try_write_candidate(read_cut_.read_cut(drawn.value().cut), drawn.value().usages, call);
    return true;
}

#undef DAG_HELPER_CREATOR_TEMPLATE
#undef DAG_HELPER_CREATOR

#endif
