#ifndef CUT_REPLACER_HPP
#define CUT_REPLACER_HPP

#include <cstddef>
#include <iterator>
#include <memory>
#include <utility>
#include <vector>
#include "infrastructure/invocation.hpp"
#include "infrastructure/invocation_releaser.hpp"
#include "value_objects/cut_replacement.hpp"
#include "value_objects/planted_call.hpp"
#include "value_objects/record.hpp"
#include "value_objects/replacement_row.hpp"

// Writes a prepared replacement, with no evaluation: the cut's syntax becomes one call to the candidate, and in every
// row the cut's records become that call's record, whose invocations are accepted, and everything above is told the
// new steps. Rows are written in the replacement's order, so a row made inside another row's call finds that call's
// record already in place. The records taken out are dropped only at the end, with the invocations made under them.
template<typename IReplaceSyntax, typename IReplaceRecords, typename IAcceptInvocation, typename IPropagateSteps>
struct cut_replacer {
    cut_replacer(IReplaceSyntax& replace_syntax, IReplaceRecords& replace_records,
                 IAcceptInvocation& accept_invocation, IPropagateSteps& propagate_steps);
    void replace_cut(cut_replacement replacement);
private:
    IReplaceSyntax& replace_syntax_;
    IReplaceRecords& replace_records_;
    IAcceptInvocation& accept_invocation_;
    IPropagateSteps& propagate_steps_;
};

#define CUT_REPLACER_TEMPLATE \
    template<typename IReplaceSyntax, typename IReplaceRecords, typename IAcceptInvocation, typename IPropagateSteps>
#define CUT_REPLACER cut_replacer<IReplaceSyntax, IReplaceRecords, IAcceptInvocation, IPropagateSteps>

CUT_REPLACER_TEMPLATE
CUT_REPLACER::cut_replacer(IReplaceSyntax& replace_syntax, IReplaceRecords& replace_records,
                           IAcceptInvocation& accept_invocation, IPropagateSteps& propagate_steps)
    : replace_syntax_(replace_syntax)
    , replace_records_(replace_records)
    , accept_invocation_(accept_invocation)
    , propagate_steps_(propagate_steps) {}

CUT_REPLACER_TEMPLATE
void CUT_REPLACER::replace_cut(cut_replacement replacement) {
    const planted_call planted =
        replace_syntax_.replace_syntax(replacement.replaced, replacement.region, replacement.candidate);
    std::vector<record> dropped;
    for (replacement_row& row : replacement.rows) {
        const size_t added_steps = row.call_record.steps;
        std::vector<invocation*> made;
        for (const std::unique_ptr<invocation, invocation_releaser>& subcall : row.call_record.subcalls)
            made.push_back(subcall.get());

        std::vector<record> taken =
            replace_records_.replace_records(*row.row, replacement.region, planted, std::move(row.call_record));
        dropped.insert(dropped.end(), std::make_move_iterator(taken.begin()), std::make_move_iterator(taken.end()));
        for (invocation* const accepted : made)
            accept_invocation_.accept_invocation(*accepted);
        propagate_steps_.propagate_steps(*row.row, added_steps, row.freed_steps);
    }
}

#undef CUT_REPLACER_TEMPLATE
#undef CUT_REPLACER

#endif
