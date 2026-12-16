#ifndef CANDIDATE_FITTER_HPP
#define CANDIDATE_FITTER_HPP

#include <cstddef>
#include <memory>
#include <optional>
#include <unordered_map>
#include <utility>
#include <variant>
#include <vector>
#include "value_objects/cut_row.hpp"
#include "value_objects/evaluation.hpp"
#include "value_objects/function_definition.hpp"
#include "value_objects/function_signature.hpp"
#include "value_objects/replacement.hpp"
#include "value_objects/traced_cut.hpp"

// Shows that a candidate can replace a cut, without touching the model: the candidate is called on what the cut saw in
// every row, all the rows of one evaluation at once, and must give what the cut gave. Each trace record has one counter
// for all of its rows: its slack plus the steps the cut's interior took there, so the candidate may spend what the cut
// frees and what the record had left, and no more. A candidate can run the cut's expression again, through a function
// it is handed; those evaluations hold the cut too, so the candidate is called on them as well, under the same counter,
// which first gets back what their interiors took. That refund comes after the call that made them, so a candidate that
// only fits once it is refunded is refused: the counter is conservative, never generous. Returns nothing if the
// candidate has the wrong number of inputs, would make a cycle, disagrees anywhere, or runs out of steps.
template<typename IDetectCycle, typename IFindSlack, typename IFitColumns, typename IFindEvaluations,
         typename IReadRows>
struct candidate_fitter {
    candidate_fitter(IDetectCycle& detect_cycle, IFindSlack& find_slack, IFitColumns& fit_columns,
                     IFindEvaluations& find_evaluations, IReadRows& read_rows);
    std::optional<replacement> fit_candidate(const traced_cut& traced,
                                             std::shared_ptr<const function_definition> candidate) const;
private:
    bool fit_row(replacement& fitted, const cut_row& row, size_t& counter) const;

    IDetectCycle& detect_cycle_;
    IFindSlack& find_slack_;
    IFitColumns& fit_columns_;
    IFindEvaluations& find_evaluations_;
    IReadRows& read_rows_;
};

#define CANDIDATE_FITTER_TEMPLATE                                                                          \
    template<typename IDetectCycle, typename IFindSlack, typename IFitColumns, typename IFindEvaluations, \
             typename IReadRows>
#define CANDIDATE_FITTER candidate_fitter<IDetectCycle, IFindSlack, IFitColumns, IFindEvaluations, IReadRows>

CANDIDATE_FITTER_TEMPLATE
CANDIDATE_FITTER::candidate_fitter(IDetectCycle& detect_cycle, IFindSlack& find_slack, IFitColumns& fit_columns,
                                   IFindEvaluations& find_evaluations, IReadRows& read_rows)
    : detect_cycle_(detect_cycle)
    , find_slack_(find_slack)
    , fit_columns_(fit_columns)
    , find_evaluations_(find_evaluations)
    , read_rows_(read_rows) {}

CANDIDATE_FITTER_TEMPLATE
std::optional<replacement> CANDIDATE_FITTER::fit_candidate(
    const traced_cut& traced, std::shared_ptr<const function_definition> candidate) const {
    const bool takes_the_inputs = candidate->parameter_count == traced.signature.parameter_count;
    if (!takes_the_inputs) return std::nullopt;
    if (detect_cycle_.detect_cycle(*candidate, traced.cut.expression)) return std::nullopt;
    std::unordered_map<const record*, size_t> counters;
    for (const cut_row& row : traced.rows) {
        const auto counter = counters.emplace(row.trace_record, 0);
        if (counter.second) counter.first->second = find_slack_.find_slack(*row.trace_record);
        counter.first->second += row.interior_steps;
    }
    replacement fitted{.cut = traced.cut, .region = traced.region, .candidate = std::move(candidate), .rows = {}};
    for (const cut_row& row : traced.rows)
        if (!fit_row(fitted, row, counters.at(row.trace_record))) return std::nullopt;
    return fitted;
}

// Fits the candidate on one cut row (one evaluation, all of its rows at once), then on the rows of the cut's expression
// that its call evaluated.
CANDIDATE_FITTER_TEMPLATE
bool CANDIDATE_FITTER::fit_row(replacement& fitted, const cut_row& row, size_t& counter) const {
    std::optional<record> call = fit_columns_.fit_columns(*fitted.candidate, row.seen, counter);
    if (!call.has_value()) return false;
    const std::vector<cut_row> nested = read_rows_.read_rows(
        fitted.cut, fitted.region, *row.trace_record,
        find_evaluations_.find_evaluations(call.value(), fitted.cut.expression, fitted.region.interior));
    fitted.rows.push_back(
        replacement_row{
            .evaluation = row.evaluation, .trace_record = row.trace_record, .call = std::move(call.value())});
    for (const cut_row& inner : nested) {
        counter += inner.interior_steps;
        if (!fit_row(fitted, inner, counter)) return false;
    }
    return true;
}

#undef CANDIDATE_FITTER_TEMPLATE
#undef CANDIDATE_FITTER

#endif
