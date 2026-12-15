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

// Writes a candidate in a cut's place, whatever its size, if it agrees with the cut on every input the cut sees (the
// one rule) within every example's steps; the candidate's call is then inlined, so its syntax takes the cut's place
// (or left as a call, if inlining would compute an argument twice). Returns whether the model changed.
template<typename IFitCandidate, typename IReplaceCut, typename ITryInlineCall>
struct candidate_writer {
    candidate_writer(IFitCandidate& fit_candidate, IReplaceCut& replace_cut, ITryInlineCall& try_inline_call);
    bool try_write_candidate(const traced_cut& traced, std::shared_ptr<const function_definition> candidate);
private:
    IFitCandidate& fit_candidate_;
    IReplaceCut& replace_cut_;
    ITryInlineCall& try_inline_call_;
};

#define CANDIDATE_WRITER_TEMPLATE template<typename IFitCandidate, typename IReplaceCut, typename ITryInlineCall>
#define CANDIDATE_WRITER candidate_writer<IFitCandidate, IReplaceCut, ITryInlineCall>

CANDIDATE_WRITER_TEMPLATE
CANDIDATE_WRITER::candidate_writer(IFitCandidate& fit_candidate, IReplaceCut& replace_cut,
                                   ITryInlineCall& try_inline_call)
    : fit_candidate_(fit_candidate)
    , replace_cut_(replace_cut)
    , try_inline_call_(try_inline_call) {}

CANDIDATE_WRITER_TEMPLATE
bool CANDIDATE_WRITER::try_write_candidate(const traced_cut& traced,
                                           std::shared_ptr<const function_definition> candidate) {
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
