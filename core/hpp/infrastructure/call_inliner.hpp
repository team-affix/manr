#ifndef CALL_INLINER_HPP
#define CALL_INLINER_HPP

#include <cstddef>
#include <iterator>
#include <optional>
#include <vector>
#include "infrastructure/body.hpp"
#include "infrastructure/invocation.hpp"
#include "infrastructure/step_charger.hpp"
#include "value_objects/inlined_call.hpp"
#include "value_objects/node_id.hpp"
#include "value_objects/record.hpp"

// Inlines a call to a body, with no evaluation: a law, so it holds on every input and needs no check. The caller's
// syntax takes the callee's in place of the call, and in every invocation of the caller the callee invocation's
// records take the call record's place. Each row then spends one call less, and what its unread arguments spent. An
// invocation of the caller made under an unread argument of another is left alone: it goes with that argument's
// records, which are dropped at the end. Returns false, changing nothing, when the syntax cannot be inlined.
template<typename ITryInlineSyntax, typename IInlineRecords, typename IGetAcceptedInvocations,
         typename IFindSurvivors, typename IPropagateSteps>
struct call_inliner {
    call_inliner(ITryInlineSyntax& try_inline_syntax, IInlineRecords& inline_records,
                 IGetAcceptedInvocations& get_accepted_invocations, IFindSurvivors& find_survivors,
                 IPropagateSteps& propagate_steps);
    bool try_inline_call(body& caller, node_id call_node);
private:
    ITryInlineSyntax& try_inline_syntax_;
    IInlineRecords& inline_records_;
    IGetAcceptedInvocations& get_accepted_invocations_;
    IFindSurvivors& find_survivors_;
    IPropagateSteps& propagate_steps_;
};

#define CALL_INLINER_TEMPLATE                                                                              \
    template<typename ITryInlineSyntax, typename IInlineRecords, typename IGetAcceptedInvocations, \
             typename IFindSurvivors, typename IPropagateSteps>
#define CALL_INLINER \
    call_inliner<ITryInlineSyntax, IInlineRecords, IGetAcceptedInvocations, IFindSurvivors, IPropagateSteps>

CALL_INLINER_TEMPLATE
CALL_INLINER::call_inliner(ITryInlineSyntax& try_inline_syntax, IInlineRecords& inline_records,
                           IGetAcceptedInvocations& get_accepted_invocations, IFindSurvivors& find_survivors,
                           IPropagateSteps& propagate_steps)
    : try_inline_syntax_(try_inline_syntax)
    , inline_records_(inline_records)
    , get_accepted_invocations_(get_accepted_invocations)
    , find_survivors_(find_survivors)
    , propagate_steps_(propagate_steps) {}

CALL_INLINER_TEMPLATE
bool CALL_INLINER::try_inline_call(body& caller, node_id call_node) {
    const std::optional<inlined_call> inlined = try_inline_syntax_.try_inline_syntax(caller, call_node);
    if (!inlined.has_value()) return false;

    const std::vector<invocation*> rows = find_survivors_.find_survivors(
        get_accepted_invocations_.get_accepted_invocations(&caller), inlined.value().unread);
    std::vector<record> dropped;
    for (invocation* const row : rows) {
        size_t removed_steps = k_call_steps;
        for (const node_id erased : inlined.value().unread)
            removed_steps += row->get_record(erased).steps;
        std::vector<record> taken = inline_records_.inline_records(*row, call_node, inlined.value());
        dropped.insert(dropped.end(), std::make_move_iterator(taken.begin()), std::make_move_iterator(taken.end()));
        propagate_steps_.propagate_steps(*row, 0, removed_steps);
    }
    return true;
}

#undef CALL_INLINER_TEMPLATE
#undef CALL_INLINER

#endif
