#ifndef REDUCER_HPP
#define REDUCER_HPP

#include <cstddef>
#include <optional>
#include <utility>
#include "value_objects/cut_call.hpp"
#include "value_objects/expression.hpp"
#include "value_objects/step.hpp"

// Reduces a traced model by cut replacement until no step gains: each step swaps a cut for a call to a candidate
// that agrees with it on every input the cut sees, then inlines the call, so the candidate's syntax takes the cut's
// place. Returns the number of steps taken.
template<typename IFindStep, typename IReplaceCut, typename ITryInlineCall>
struct reducer {
    reducer(IFindStep& find_step, IReplaceCut& replace_cut, ITryInlineCall& try_inline_call);
    size_t reduce(expression& model);
private:
    IFindStep& find_step_;
    IReplaceCut& replace_cut_;
    ITryInlineCall& try_inline_call_;
};

#define REDUCER_TEMPLATE template<typename IFindStep, typename IReplaceCut, typename ITryInlineCall>
#define REDUCER reducer<IFindStep, IReplaceCut, ITryInlineCall>

REDUCER_TEMPLATE
REDUCER::reducer(IFindStep& find_step, IReplaceCut& replace_cut, ITryInlineCall& try_inline_call)
    : find_step_(find_step)
    , replace_cut_(replace_cut)
    , try_inline_call_(try_inline_call) {}

REDUCER_TEMPLATE
size_t REDUCER::reduce(expression& model) {
    size_t taken = 0;
    for (std::optional<step> next = find_step_.find_step(model); next.has_value();
         next = find_step_.find_step(model)) {
        expression& caller = *next.value().replacement.cut.expression;
        const cut_call call = replace_cut_.replace_cut(std::move(next.value().replacement));
        try_inline_call_.try_inline_call(caller, call.call_node);
        ++taken;
    }
    return taken;
}

#undef REDUCER_TEMPLATE
#undef REDUCER

#endif
