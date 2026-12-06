#ifndef REPLACEMENT_PREPARER_HPP
#define REPLACEMENT_PREPARER_HPP

#include <cstddef>
#include <memory>
#include <optional>
#include <unordered_map>
#include <utility>
#include <variant>
#include <vector>
#include "infrastructure/invocation.hpp"
#include "value_objects/cut_replacement.hpp"
#include "value_objects/cut_row.hpp"
#include "value_objects/cut_trace.hpp"
#include "value_objects/function_definition.hpp"
#include "value_objects/function_signature.hpp"
#include "value_objects/record.hpp"
#include "value_objects/replacement_row.hpp"

// Shows that a candidate can replace a cut, without touching the model: the candidate is called on what the cut saw
// in every row and must give what the cut gave. Each data row has one counter for all of its rows: its slack plus the
// steps the cut's interior took there, so the candidate may spend what the cut frees and what the row had left, and
// no more. A candidate can run the cut's body again, through a function it is handed; those invocations hold the cut
// too, so the candidate is called on them as well, under the same counter, which first gets back what their
// interiors took. That refund comes after the call that made them, so a candidate that only fits once it is refunded
// is refused: the counter is conservative, never generous. Returns nothing, and leaves nothing behind, if the
// candidate has the wrong type, reaches the cut's body, disagrees anywhere, or runs out of steps.
template<typename IDetectMention, typename IFindRoot, typename IFindSlack, typename ITryTrace,
         typename IGetScratchInvocations, typename IFindSurvivors, typename IReadRows>
struct replacement_preparer {
    replacement_preparer(IDetectMention& detect_mention, IFindRoot& find_root, IFindSlack& find_slack,
                         ITryTrace& try_trace, IGetScratchInvocations& get_scratch_invocations,
                         IFindSurvivors& find_survivors, IReadRows& read_rows);
    std::optional<cut_replacement> try_prepare(const cut_trace& trace,
                                               std::shared_ptr<const function_definition> candidate);
private:
    bool try_trace_row(cut_replacement& prepared, const cut_row& row, size_t& counter, size_t& read_count);

    IDetectMention& detect_mention_;
    IFindRoot& find_root_;
    IFindSlack& find_slack_;
    ITryTrace& try_trace_;
    IGetScratchInvocations& get_scratch_invocations_;
    IFindSurvivors& find_survivors_;
    IReadRows& read_rows_;
};

#define REPLACEMENT_PREPARER_TEMPLATE                                                               \
    template<typename IDetectMention, typename IFindRoot, typename IFindSlack, typename ITryTrace, \
             typename IGetScratchInvocations, typename IFindSurvivors, typename IReadRows>
#define REPLACEMENT_PREPARER                                                                                  \
    replacement_preparer<IDetectMention, IFindRoot, IFindSlack, ITryTrace, IGetScratchInvocations, \
                         IFindSurvivors, IReadRows>

REPLACEMENT_PREPARER_TEMPLATE
REPLACEMENT_PREPARER::replacement_preparer(IDetectMention& detect_mention, IFindRoot& find_root,
                                           IFindSlack& find_slack, ITryTrace& try_trace,
                                           IGetScratchInvocations& get_scratch_invocations,
                                           IFindSurvivors& find_survivors, IReadRows& read_rows)
    : detect_mention_(detect_mention)
    , find_root_(find_root)
    , find_slack_(find_slack)
    , try_trace_(try_trace)
    , get_scratch_invocations_(get_scratch_invocations)
    , find_survivors_(find_survivors)
    , read_rows_(read_rows) {}

REPLACEMENT_PREPARER_TEMPLATE
std::optional<cut_replacement> REPLACEMENT_PREPARER::try_prepare(
    const cut_trace& trace, std::shared_ptr<const function_definition> candidate) {
    const bool fits = std::get<function_signature>(candidate->function_type->content) == trace.signature;
    if (!fits) return std::nullopt;
    if (detect_mention_.detect_mention(*candidate, trace.traced.body)) return std::nullopt;

    std::vector<invocation*> roots;
    std::unordered_map<const invocation*, size_t> counters;
    for (const cut_row& row : trace.rows) {
        invocation* const root = find_root_.find_root(*row.row);
        roots.push_back(root);
        const auto counter = counters.emplace(root, 0);
        if (counter.second) counter.first->second = find_slack_.find_slack(root);
        counter.first->second += row.freed_steps;
    }

    cut_replacement prepared{
        .replaced = trace.traced, .region = trace.region, .candidate = std::move(candidate), .rows = {}};
    size_t read_count = get_scratch_invocations_.get_scratch_invocations(trace.traced.body).size();
    for (size_t index = 0; index < trace.rows.size(); ++index)
        if (!try_trace_row(prepared, trace.rows[index], counters.at(roots[index]), read_count)) return std::nullopt;
    return prepared;
}

// Traces the candidate on one row, then on the rows of the cut's body that the call made and the replacement would
// not remove. `read_count` is how many scratch invocations of the cut's body were read so far: nothing is destroyed
// or accepted while preparing, so the ones a call made are the ones listed after them.
REPLACEMENT_PREPARER_TEMPLATE
bool REPLACEMENT_PREPARER::try_trace_row(cut_replacement& prepared, const cut_row& row, size_t& counter,
                                         size_t& read_count) {
    std::optional<record> call_record = try_trace_.try_trace(*prepared.candidate, row.seen, counter);
    if (!call_record.has_value()) return false;
    prepared.rows.push_back(replacement_row{
        .row = row.row, .call_record = std::move(call_record.value()), .freed_steps = row.freed_steps});

    const std::vector<invocation*>& scratch = get_scratch_invocations_.get_scratch_invocations(prepared.replaced.body);
    const std::vector<invocation*> made(scratch.begin() + read_count, scratch.end());
    read_count = scratch.size();
    const std::vector<invocation*> survivors = find_survivors_.find_survivors(made, prepared.region.interior);
    for (const cut_row& nested : read_rows_.read_rows(prepared.replaced, prepared.region, survivors)) {
        counter += nested.freed_steps;
        if (!try_trace_row(prepared, nested, counter, read_count)) return false;
    }
    return true;
}

#undef REPLACEMENT_PREPARER_TEMPLATE
#undef REPLACEMENT_PREPARER

#endif
