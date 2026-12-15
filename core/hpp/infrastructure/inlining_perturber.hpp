#ifndef INLINING_PERTURBER_HPP
#define INLINING_PERTURBER_HPP

#include <utility>
#include <variant>
#include <vector>
#include "value_objects/expression.hpp"
#include "value_objects/node.hpp"
#include "value_objects/node_id.hpp"

// Inlines a call of a helper, chosen at random among every call of a helper in the model and its helpers, as listed
// where what the model reaches is kept: the law between contexts that undoes an extraction. Returns whether the model
// changed.
template<typename IGetCallCount, typename IGetCall, typename ITryInlineCall, typename IDraw>
struct inlining_perturber {
    inlining_perturber(IGetCallCount& get_call_count, IGetCall& get_call, ITryInlineCall& try_inline_call,
                       IDraw& draw);
    bool perturb_inlining(expression& model);
private:
    IGetCallCount& get_call_count_;
    IGetCall& get_call_;
    ITryInlineCall& try_inline_call_;
    IDraw& draw_;
};

#define INLINING_PERTURBER_TEMPLATE \
    template<typename IGetCallCount, typename IGetCall, typename ITryInlineCall, typename IDraw>
#define INLINING_PERTURBER inlining_perturber<IGetCallCount, IGetCall, ITryInlineCall, IDraw>

INLINING_PERTURBER_TEMPLATE
INLINING_PERTURBER::inlining_perturber(IGetCallCount& get_call_count, IGetCall& get_call,
                                       ITryInlineCall& try_inline_call, IDraw& draw)
    : get_call_count_(get_call_count)
    , get_call_(get_call)
    , try_inline_call_(try_inline_call)
    , draw_(draw) {}

INLINING_PERTURBER_TEMPLATE
bool INLINING_PERTURBER::perturb_inlining(expression&) {
    const size_t call_count = get_call_count_.get_call_count();
    if (call_count == 0) return false;
    const auto [caller, call_node] = get_call_.get_call(draw_.draw(call_count));
    return try_inline_call_.try_inline_call(*caller, call_node);
}

#undef INLINING_PERTURBER_TEMPLATE
#undef INLINING_PERTURBER

#endif
