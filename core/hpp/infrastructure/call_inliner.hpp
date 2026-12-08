#ifndef CALL_INLINER_HPP
#define CALL_INLINER_HPP

#include <optional>
#include <vector>
#include "value_objects/evaluation.hpp"
#include "value_objects/expression.hpp"
#include "value_objects/inlined_call.hpp"
#include "value_objects/node_id.hpp"

// Inlines a call to an expression's definition, with no evaluation: a law, the mirror image of extracting a cut, so
// it holds on every input and needs no check. The caller's syntax takes the callee's in place of the call, and in
// every evaluation of the caller the callee evaluation's records take the call record's place. Each row then spends
// one call less, and what its unread arguments spent. An evaluation of the caller under an unread argument of another
// is left alone: it goes with that argument's records. Returns false, changing nothing, when the syntax cannot be
// inlined.
template<typename ITryInlineSyntax, typename IGetRecords, typename IFindEvaluations, typename IInlineRecords>
struct call_inliner {
    call_inliner(ITryInlineSyntax& try_inline_syntax, IGetRecords& get_records, IFindEvaluations& find_evaluations,
                 IInlineRecords& inline_records);
    bool try_inline_call(expression& caller, node_id call_node);
private:
    ITryInlineSyntax& try_inline_syntax_;
    IGetRecords& get_records_;
    IFindEvaluations& find_evaluations_;
    IInlineRecords& inline_records_;
};

#define CALL_INLINER_TEMPLATE \
    template<typename ITryInlineSyntax, typename IGetRecords, typename IFindEvaluations, typename IInlineRecords>
#define CALL_INLINER call_inliner<ITryInlineSyntax, IGetRecords, IFindEvaluations, IInlineRecords>

CALL_INLINER_TEMPLATE
CALL_INLINER::call_inliner(ITryInlineSyntax& try_inline_syntax, IGetRecords& get_records,
                           IFindEvaluations& find_evaluations, IInlineRecords& inline_records)
    : try_inline_syntax_(try_inline_syntax)
    , get_records_(get_records)
    , find_evaluations_(find_evaluations)
    , inline_records_(inline_records) {}

CALL_INLINER_TEMPLATE
bool CALL_INLINER::try_inline_call(expression& caller, node_id call_node) {
    const std::optional<inlined_call> inlined = try_inline_syntax_.try_inline_syntax(caller, call_node);
    if (!inlined.has_value()) return false;
    std::vector<evaluation*> evaluations;
    for (record& root : get_records_.get_records()) {
        const std::vector<evaluation*> found =
            find_evaluations_.find_evaluations(root, &caller, inlined.value().erased);
        evaluations.insert(evaluations.end(), found.begin(), found.end());
    }
    for (evaluation* const inlined_into : evaluations)
        inline_records_.inline_records(*inlined_into, call_node, inlined.value());
    return true;
}

#undef CALL_INLINER_TEMPLATE
#undef CALL_INLINER

#endif
