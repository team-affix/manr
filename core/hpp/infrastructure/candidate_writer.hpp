#ifndef CANDIDATE_WRITER_HPP
#define CANDIDATE_WRITER_HPP

#include <memory>
#include <optional>
#include <utility>
#include "value_objects/cut_call.hpp"
#include "value_objects/expression.hpp"
#include "value_objects/function_definition.hpp"
#include "value_objects/replacement.hpp"
#include "value_objects/traced_cut.hpp"

// Writes a candidate in a cut's place, if the acceptor takes the change in size and the candidate agrees with the cut
// on every input the cut sees (the one rule); the candidate's call is then inlined, so its syntax takes the cut's
// place. The model may grow. Returns whether it changed.
template<typename IFindGain, typename IAcceptMove, typename IFitCandidate, typename IReplaceCut,
         typename ITryInlineCall>
struct candidate_writer {
    candidate_writer(IFindGain& find_gain, IAcceptMove& accept_move, IFitCandidate& fit_candidate,
                     IReplaceCut& replace_cut, ITryInlineCall& try_inline_call);
    bool try_write_candidate(const traced_cut& traced, std::shared_ptr<const function_definition> candidate,
                             expression& model);
private:
    IFindGain& find_gain_;
    IAcceptMove& accept_move_;
    IFitCandidate& fit_candidate_;
    IReplaceCut& replace_cut_;
    ITryInlineCall& try_inline_call_;
};

#define CANDIDATE_WRITER_TEMPLATE                                                                                  \
    template<typename IFindGain, typename IAcceptMove, typename IFitCandidate, typename IReplaceCut,              \
             typename ITryInlineCall>
#define CANDIDATE_WRITER candidate_writer<IFindGain, IAcceptMove, IFitCandidate, IReplaceCut, ITryInlineCall>

CANDIDATE_WRITER_TEMPLATE
CANDIDATE_WRITER::candidate_writer(IFindGain& find_gain, IAcceptMove& accept_move, IFitCandidate& fit_candidate,
                                   IReplaceCut& replace_cut, ITryInlineCall& try_inline_call)
    : find_gain_(find_gain)
    , accept_move_(accept_move)
    , fit_candidate_(fit_candidate)
    , replace_cut_(replace_cut)
    , try_inline_call_(try_inline_call) {}

CANDIDATE_WRITER_TEMPLATE
bool CANDIDATE_WRITER::try_write_candidate(const traced_cut& traced,
                                           std::shared_ptr<const function_definition> candidate, expression& model) {
    const std::optional<long long> gain = find_gain_.find_gain(traced, *candidate, model);
    if (!gain.has_value() || !accept_move_.accept_move(gain.value())) return false;
    std::optional<replacement> fitted = fit_candidate_.fit_candidate(traced, std::move(candidate));
    if (!fitted.has_value()) return false;
    expression& caller = *fitted.value().cut.expression;
    const cut_call call = replace_cut_.replace_cut(std::move(fitted.value()));
    try_inline_call_.try_inline_call(caller, call.call_node);
    return true;
}

#undef CANDIDATE_WRITER_TEMPLATE
#undef CANDIDATE_WRITER

#endif
