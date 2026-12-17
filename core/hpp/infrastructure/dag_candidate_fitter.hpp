#ifndef DAG_CANDIDATE_FITTER_HPP
#define DAG_CANDIDATE_FITTER_HPP

#include <cstddef>
#include <memory>
#include <optional>
#include <unordered_map>
#include <utility>
#include <vector>
#include "value_objects/cut_row.hpp"
#include "value_objects/dag_usage.hpp"
#include "value_objects/dag_write_plan.hpp"
#include "value_objects/function_definition.hpp"
#include "value_objects/evaluation.hpp"
#include "value_objects/replacement.hpp"
#include "value_objects/traced_cut.hpp"

// Shows that a candidate can replace a cut of shared syntax, without touching the model: the candidate is called on
// what the cut saw in every row, all the rows of one evaluation at once, and must give what the cut gave. Each trace
// record has one counter for all of its rows: its slack, plus the steps the write would free there, plus the steps of
// the existing nodes the candidate's would be, which its call charges again although the write keeps them; so the
// candidate may spend no more than the write leaves room for. The cut is in the model, which nothing calls, so the
// candidate's calls never evaluate it again. Returns nothing if the candidate has the wrong number of inputs, would
// make a cycle, cannot be written, disagrees anywhere, or runs out of steps.
template<typename IDetectCycle, typename IPlanWrite, typename IFindSlack, typename ICountSteps, typename IFitColumns>
struct dag_candidate_fitter {
    dag_candidate_fitter(IDetectCycle& detect_cycle, IPlanWrite& plan_write, IFindSlack& find_slack,
                         ICountSteps& count_steps, IFitColumns& fit_columns);
    std::optional<replacement> fit_candidate(const traced_cut& traced, const std::vector<dag_usage>& usages,
                                             std::shared_ptr<const function_definition> candidate) const;
private:
    IDetectCycle& detect_cycle_;
    IPlanWrite& plan_write_;
    IFindSlack& find_slack_;
    ICountSteps& count_steps_;
    IFitColumns& fit_columns_;
};

#define DAG_CANDIDATE_FITTER_TEMPLATE                                                                                \
    template<typename IDetectCycle, typename IPlanWrite, typename IFindSlack, typename ICountSteps,                  \
             typename IFitColumns>
#define DAG_CANDIDATE_FITTER dag_candidate_fitter<IDetectCycle, IPlanWrite, IFindSlack, ICountSteps, IFitColumns>

DAG_CANDIDATE_FITTER_TEMPLATE
DAG_CANDIDATE_FITTER::dag_candidate_fitter(IDetectCycle& detect_cycle, IPlanWrite& plan_write,
                                           IFindSlack& find_slack, ICountSteps& count_steps,
                                           IFitColumns& fit_columns)
    : detect_cycle_(detect_cycle)
    , plan_write_(plan_write)
    , find_slack_(find_slack)
    , count_steps_(count_steps)
    , fit_columns_(fit_columns) {}

DAG_CANDIDATE_FITTER_TEMPLATE
std::optional<replacement> DAG_CANDIDATE_FITTER::fit_candidate(
    const traced_cut& traced, const std::vector<dag_usage>& usages,
    std::shared_ptr<const function_definition> candidate) const {
    const bool takes_the_inputs = candidate->parameter_count == traced.signature.parameter_count;
    if (!takes_the_inputs) return std::nullopt;
    if (detect_cycle_.detect_cycle(*candidate, traced.cut.expression)) return std::nullopt;
    const std::optional<dag_write_plan> planned = plan_write_.plan_write(traced, usages, *candidate);
    if (!planned.has_value()) return std::nullopt;
    std::unordered_map<const record*, size_t> counters;
    for (const cut_row& row : traced.rows) {
        const auto counter = counters.emplace(row.trace_record, 0);
        if (counter.second) counter.first->second = find_slack_.find_slack(*row.trace_record);
        for (const node_id freed : planned.value().freed)
            counter.first->second += count_steps_.count_steps(row.evaluation->records.at(freed));
        for (const node_id reused : planned.value().reused)
            counter.first->second += count_steps_.count_steps(row.evaluation->records.at(reused));
    }
    replacement fitted{.cut = traced.cut, .region = traced.region, .candidate = std::move(candidate), .rows = {}};
    for (const cut_row& row : traced.rows) {
        std::optional<record> call =
            fit_columns_.fit_columns(*fitted.candidate, row.seen, counters.at(row.trace_record));
        if (!call.has_value()) return std::nullopt;
        fitted.rows.push_back(replacement_row{
            .evaluation = row.evaluation, .trace_record = row.trace_record, .call = std::move(call.value())});
    }
    return fitted;
}

#undef DAG_CANDIDATE_FITTER_TEMPLATE
#undef DAG_CANDIDATE_FITTER

#endif
