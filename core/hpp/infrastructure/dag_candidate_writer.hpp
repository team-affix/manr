#ifndef DAG_CANDIDATE_WRITER_HPP
#define DAG_CANDIDATE_WRITER_HPP

#include <memory>
#include <optional>
#include <utility>
#include <vector>
#include "value_objects/dag_usage.hpp"
#include "value_objects/function_definition.hpp"
#include "value_objects/replacement.hpp"
#include "value_objects/traced_cut.hpp"

// Writes a candidate in place of the chosen usages of a cut's root in shared syntax, whatever its size, if it agrees
// with the cut on every input the cut sees (the one rule) within every example's steps: its syntax takes the cut's
// place, sharing whatever already exists. Returns whether the model changed.
template<typename IFitCandidate, typename IReplaceCut>
struct dag_candidate_writer {
    dag_candidate_writer(IFitCandidate& fit_candidate, IReplaceCut& replace_cut);
    bool try_write_candidate(const traced_cut& traced, const std::vector<dag_usage>& usages,
                             std::shared_ptr<const function_definition> candidate);
private:
    IFitCandidate& fit_candidate_;
    IReplaceCut& replace_cut_;
};

#define DAG_CANDIDATE_WRITER_TEMPLATE template<typename IFitCandidate, typename IReplaceCut>
#define DAG_CANDIDATE_WRITER dag_candidate_writer<IFitCandidate, IReplaceCut>

DAG_CANDIDATE_WRITER_TEMPLATE
DAG_CANDIDATE_WRITER::dag_candidate_writer(IFitCandidate& fit_candidate, IReplaceCut& replace_cut)
    : fit_candidate_(fit_candidate)
    , replace_cut_(replace_cut) {}

DAG_CANDIDATE_WRITER_TEMPLATE
bool DAG_CANDIDATE_WRITER::try_write_candidate(const traced_cut& traced, const std::vector<dag_usage>& usages,
                                               std::shared_ptr<const function_definition> candidate) {
    std::optional<replacement> fitted = fit_candidate_.fit_candidate(traced, usages, std::move(candidate));
    if (!fitted.has_value()) return false;
    replace_cut_.replace_cut(std::move(fitted.value()), usages);
    return true;
}

#undef DAG_CANDIDATE_WRITER_TEMPLATE
#undef DAG_CANDIDATE_WRITER

#endif
