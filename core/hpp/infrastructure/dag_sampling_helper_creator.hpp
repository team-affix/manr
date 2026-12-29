#ifndef DAG_SAMPLING_HELPER_CREATOR_HPP
#define DAG_SAMPLING_HELPER_CREATOR_HPP

#include <cstddef>
#include <optional>
#include "infrastructure/helper_creator.hpp"
#include "value_objects/dag_cut.hpp"
#include "value_objects/expression.hpp"
#include "value_objects/traced_cut.hpp"

inline constexpr size_t k_core_default_partner_samples = 100;

// Creates a helper that two cuts of shared syntax share, keeping nothing between calls: one cut is drawn, then up to
// `partner_samples` more are, each from anywhere the model reaches, and each that could be the drawn cut's partner (it
// is large enough, has rows, takes as many inputs and does not overlap it) is tried both ways: its syntax as the
// helper, called where the drawn cut is, then the drawn cut's syntax as the helper, called where it is. The first way
// that can be shared is, and the sampling ends; with none, nothing changes, and a later call may find one. Both cuts
// are read off the model as it is, so neither can be out of date. Returns whether the model changed.
template<typename IMakeCut0, typename IMakeCut1, typename IReadCut, typename IDetectOverlap, typename ITryShareHelper>
struct dag_sampling_helper_creator {
    dag_sampling_helper_creator(IMakeCut0& make_cut0, IMakeCut1& make_cut1, IReadCut& read_cut,
                                IDetectOverlap& detect_overlap, ITryShareHelper& try_share_helper,
                                size_t partner_samples = k_core_default_partner_samples);
    bool try_create_helper(expression& model);
private:
    IMakeCut0& make_cut0_;
    IMakeCut1& make_cut1_;
    IReadCut& read_cut_;
    IDetectOverlap& detect_overlap_;
    ITryShareHelper& try_share_helper_;
    size_t partner_samples_;
};

#define DAG_SAMPLING_HELPER_CREATOR_TEMPLATE                                                                         \
    template<typename IMakeCut0, typename IMakeCut1, typename IReadCut, typename IDetectOverlap,                     \
             typename ITryShareHelper>
#define DAG_SAMPLING_HELPER_CREATOR                                                                                  \
    dag_sampling_helper_creator<IMakeCut0, IMakeCut1, IReadCut, IDetectOverlap, ITryShareHelper>

DAG_SAMPLING_HELPER_CREATOR_TEMPLATE
DAG_SAMPLING_HELPER_CREATOR::dag_sampling_helper_creator(IMakeCut0& make_cut0, IMakeCut1& make_cut1,
                                                         IReadCut& read_cut, IDetectOverlap& detect_overlap,
                                                         ITryShareHelper& try_share_helper, size_t partner_samples)
    : make_cut0_(make_cut0)
    , make_cut1_(make_cut1)
    , read_cut_(read_cut)
    , detect_overlap_(detect_overlap)
    , try_share_helper_(try_share_helper)
    , partner_samples_(partner_samples) {}

DAG_SAMPLING_HELPER_CREATOR_TEMPLATE
bool DAG_SAMPLING_HELPER_CREATOR::try_create_helper(expression& model) {
    const std::optional<dag_cut> drawn = make_cut0_.make_cut(model);
    if (!drawn.has_value()) return false;
    const traced_cut first = read_cut_.read_cut(drawn.value().cut);
    const bool too_small = first.region.interior.size() < k_core_min_shared_cut_size;
    if (too_small || first.rows.empty()) return false;
    for (size_t sample = 0; sample < partner_samples_; ++sample) {
        const std::optional<dag_cut> sampled = make_cut1_.make_cut(model);
        if (!sampled.has_value()) return false;
        const traced_cut second = read_cut_.read_cut(sampled.value().cut);
        const bool partner = second.region.interior.size() >= k_core_min_shared_cut_size && !second.rows.empty() &&
                             second.signature == first.signature && !detect_overlap_.detect_overlap(first, second);
        if (!partner) continue;
        if (try_share_helper_.try_share_helper(second, sampled.value().usages, first, drawn.value().usages))
            return true;
        if (try_share_helper_.try_share_helper(first, drawn.value().usages, second, sampled.value().usages))
            return true;
    }
    return false;
}

#undef DAG_SAMPLING_HELPER_CREATOR_TEMPLATE
#undef DAG_SAMPLING_HELPER_CREATOR

#endif
