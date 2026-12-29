#ifndef DAG_HELPER_SHARER_HPP
#define DAG_HELPER_SHARER_HPP

#include <cstddef>
#include <memory>
#include <vector>
#include "value_objects/dag_usage.hpp"
#include "value_objects/function_definition.hpp"
#include "value_objects/traced_cut.hpp"

// Shares one helper between two cuts of shared syntax, of any two expressions the model reaches, that take as many
// inputs: the helper is a copy of the one cut, the body, and a call of it, handed the inputs in their order, must be
// able to replace each of the two by the one rule: at the other cut, the caller, it must give what that cut gives on
// every input it sees, whatever the body itself has seen; at the body it agrees by construction, and need only have
// the steps. A call is written by no other way than fitting it, so a helper that reaches the expression it would be
// called from, however many calls down, is refused there and nothing is written. Both calls are fitted before either
// is written, the caller's first, then both are written, the caller's first, the body read again in between. Returns
// whether the model changed; the body's cut stays as it was if the first write took the steps its call needed, and the
// helper then has one caller.
template<typename ICopyCut, typename IMakeName, typename IMakeWiredCall, typename IFitCandidate,
         typename ITryWriteCandidate, typename IReadCut>
struct dag_helper_sharer {
    dag_helper_sharer(ICopyCut& copy_cut, IMakeName& make_name, IMakeWiredCall& make_wired_call,
                      IFitCandidate& fit_candidate, ITryWriteCandidate& try_write_candidate, IReadCut& read_cut);
    bool try_share_helper(const traced_cut& body, const std::vector<dag_usage>& body_usages,
                          const traced_cut& caller, const std::vector<dag_usage>& caller_usages);
private:
    ICopyCut& copy_cut_;
    IMakeName& make_name_;
    IMakeWiredCall& make_wired_call_;
    IFitCandidate& fit_candidate_;
    ITryWriteCandidate& try_write_candidate_;
    IReadCut& read_cut_;
};

#define DAG_HELPER_SHARER_TEMPLATE                                                                                   \
    template<typename ICopyCut, typename IMakeName, typename IMakeWiredCall, typename IFitCandidate,                 \
             typename ITryWriteCandidate, typename IReadCut>
#define DAG_HELPER_SHARER                                                                                            \
    dag_helper_sharer<ICopyCut, IMakeName, IMakeWiredCall, IFitCandidate, ITryWriteCandidate, IReadCut>

DAG_HELPER_SHARER_TEMPLATE
DAG_HELPER_SHARER::dag_helper_sharer(ICopyCut& copy_cut, IMakeName& make_name, IMakeWiredCall& make_wired_call,
                                     IFitCandidate& fit_candidate, ITryWriteCandidate& try_write_candidate,
                                     IReadCut& read_cut)
    : copy_cut_(copy_cut)
    , make_name_(make_name)
    , make_wired_call_(make_wired_call)
    , fit_candidate_(fit_candidate)
    , try_write_candidate_(try_write_candidate)
    , read_cut_(read_cut) {}

DAG_HELPER_SHARER_TEMPLATE
bool DAG_HELPER_SHARER::try_share_helper(const traced_cut& body, const std::vector<dag_usage>& body_usages,
                                         const traced_cut& caller, const std::vector<dag_usage>& caller_usages) {
    const size_t input_count = body.signature.parameter_count;
    if (caller.signature.parameter_count != input_count) return false;
    const std::shared_ptr<const function_definition> helper =
        copy_cut_.copy_cut(body.cut, body.region, body.signature, make_name_.make_name()).helper;
    std::vector<size_t> wiring;
    for (size_t input = 0; input < input_count; ++input)
        wiring.push_back(input);
    const std::shared_ptr<const function_definition> call =
        make_wired_call_.make_wired_call(helper, wiring, input_count);
    if (!fit_candidate_.fit_candidate(caller, caller_usages, call).has_value()) return false;
    if (!fit_candidate_.fit_candidate(body, body_usages, call).has_value()) return false;
    if (!try_write_candidate_.try_write_candidate(caller, caller_usages, call)) return false;
    try_write_candidate_.try_write_candidate(read_cut_.read_cut(body.cut), body_usages, call);
    return true;
}

#undef DAG_HELPER_SHARER_TEMPLATE
#undef DAG_HELPER_SHARER

#endif
