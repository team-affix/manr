#ifndef CUT_REPLACER_HPP
#define CUT_REPLACER_HPP

#include <cstddef>
#include <utility>
#include <vector>
#include "value_objects/cut_call.hpp"
#include "value_objects/replacement.hpp"

// Writes a replacement, with no evaluation: the cut's syntax becomes one call to the candidate, and in every row the
// cut's records become that call's record. Rows are written in the replacement's order, so a row made inside another
// row's call finds that call's record already in place. Each row's trace record then takes the call's steps instead of
// the cut's: what goes and what comes are counted, never the whole trace.
template<typename IReplaceSyntax, typename IReplaceRecords, typename ICountSteps, typename IGetSteps,
         typename ISetSteps>
struct cut_replacer {
    cut_replacer(IReplaceSyntax& replace_syntax, IReplaceRecords& replace_records, ICountSteps& count_steps,
                 IGetSteps& get_steps, ISetSteps& set_steps);
    cut_call replace_cut(replacement written);
private:
    IReplaceSyntax& replace_syntax_;
    IReplaceRecords& replace_records_;
    ICountSteps& count_steps_;
    IGetSteps& get_steps_;
    ISetSteps& set_steps_;
};

#define CUT_REPLACER_TEMPLATE                                                                                    \
    template<typename IReplaceSyntax, typename IReplaceRecords, typename ICountSteps, typename IGetSteps,         \
             typename ISetSteps>
#define CUT_REPLACER cut_replacer<IReplaceSyntax, IReplaceRecords, ICountSteps, IGetSteps, ISetSteps>

CUT_REPLACER_TEMPLATE
CUT_REPLACER::cut_replacer(IReplaceSyntax& replace_syntax, IReplaceRecords& replace_records,
                           ICountSteps& count_steps, IGetSteps& get_steps, ISetSteps& set_steps)
    : replace_syntax_(replace_syntax)
    , replace_records_(replace_records)
    , count_steps_(count_steps)
    , get_steps_(get_steps)
    , set_steps_(set_steps) {}

CUT_REPLACER_TEMPLATE
cut_call CUT_REPLACER::replace_cut(replacement written) {
    const cut_call call = replace_syntax_.replace_syntax(written.cut, written.region, written.candidate);
    for (replacement_row& row : written.rows) {
        const size_t coming = count_steps_.count_steps(row.call);
        const std::vector<record> taken =
            replace_records_.replace_records(*row.evaluation, written.region, call, std::move(row.call));
        size_t going = 0;
        for (const record& gone : taken)
            going += count_steps_.count_steps(gone);
        set_steps_.set_steps(*row.trace_record, get_steps_.get_steps(*row.trace_record) + coming - going);
    }
    return call;
}

#undef CUT_REPLACER_TEMPLATE
#undef CUT_REPLACER

#endif
