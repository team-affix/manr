#ifndef CALL_INLINER_HPP
#define CALL_INLINER_HPP

#include <cstddef>
#include <optional>
#include <utility>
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
// inlined. Each trace record then takes the steps of the records taken out fewer: they are counted, never the whole
// trace.
template<typename ITryInlineSyntax, typename IGetRecords, typename IFindEvaluations, typename IInlineRecords,
         typename ICountSteps, typename IGetSteps, typename ISetSteps>
struct call_inliner {
    call_inliner(ITryInlineSyntax& try_inline_syntax, IGetRecords& get_records, IFindEvaluations& find_evaluations,
                 IInlineRecords& inline_records, ICountSteps& count_steps, IGetSteps& get_steps,
                 ISetSteps& set_steps);
    bool try_inline_call(expression& caller, node_id call_node);
private:
    ITryInlineSyntax& try_inline_syntax_;
    IGetRecords& get_records_;
    IFindEvaluations& find_evaluations_;
    IInlineRecords& inline_records_;
    ICountSteps& count_steps_;
    IGetSteps& get_steps_;
    ISetSteps& set_steps_;
};

#define CALL_INLINER_TEMPLATE                                                                                    \
    template<typename ITryInlineSyntax, typename IGetRecords, typename IFindEvaluations, typename IInlineRecords, \
             typename ICountSteps, typename IGetSteps, typename ISetSteps>
#define CALL_INLINER                                                                                             \
    call_inliner<ITryInlineSyntax, IGetRecords, IFindEvaluations, IInlineRecords, ICountSteps, IGetSteps,        \
                 ISetSteps>

CALL_INLINER_TEMPLATE
CALL_INLINER::call_inliner(ITryInlineSyntax& try_inline_syntax, IGetRecords& get_records,
                           IFindEvaluations& find_evaluations, IInlineRecords& inline_records,
                           ICountSteps& count_steps, IGetSteps& get_steps, ISetSteps& set_steps)
    : try_inline_syntax_(try_inline_syntax)
    , get_records_(get_records)
    , find_evaluations_(find_evaluations)
    , inline_records_(inline_records)
    , count_steps_(count_steps)
    , get_steps_(get_steps)
    , set_steps_(set_steps) {}

CALL_INLINER_TEMPLATE
bool CALL_INLINER::try_inline_call(expression& caller, node_id call_node) {
    const std::optional<inlined_call> inlined = try_inline_syntax_.try_inline_syntax(caller, call_node);
    if (!inlined.has_value()) return false;
    std::vector<std::pair<evaluation*, const record*>> evaluations;
    for (record& root : get_records_.get_records())
        for (evaluation* const found : find_evaluations_.find_evaluations(root, &caller, inlined.value().erased))
            evaluations.emplace_back(found, &root);
    for (const auto& [inlined_into, root] : evaluations) {
        const std::vector<record> taken = inline_records_.inline_records(*inlined_into, call_node, inlined.value());
        size_t going = 0;
        for (const record& gone : taken)
            going += count_steps_.count_steps(gone);
        set_steps_.set_steps(*root, get_steps_.get_steps(*root) - going);
    }
    return true;
}

#undef CALL_INLINER_TEMPLATE
#undef CALL_INLINER

#endif
