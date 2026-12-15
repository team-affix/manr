#ifndef INLINING_PERTURBER_HPP
#define INLINING_PERTURBER_HPP

#include <utility>
#include <variant>
#include <vector>
#include "value_objects/expression.hpp"
#include "value_objects/node.hpp"
#include "value_objects/node_id.hpp"

// Inlines a call of a helper, chosen at random among every call of a helper in the model and its helpers, as listed
// where what the model reaches is kept: the law between contexts that undoes an extraction. It inlines only calls of
// shared helpers (more than one call reaches them), or only calls of helpers called once, as it is told: inlining the
// one call of a helper never grows the model, while inlining one call of a shared helper copies its syntax, so it
// grows. A call of the other kind drawn leaves the model as it is. Returns whether the model changed.
template<typename IGetCallCount, typename IGetCall, typename IGetCallers, typename ITryInlineCall, typename IDraw>
struct inlining_perturber {
    inlining_perturber(IGetCallCount& get_call_count, IGetCall& get_call, IGetCallers& get_callers,
                       ITryInlineCall& try_inline_call, IDraw& draw, bool shared);
    bool perturb_inlining(expression& model);
private:
    IGetCallCount& get_call_count_;
    IGetCall& get_call_;
    IGetCallers& get_callers_;
    ITryInlineCall& try_inline_call_;
    IDraw& draw_;
    bool shared_;
};

#define INLINING_PERTURBER_TEMPLATE \
    template<typename IGetCallCount, typename IGetCall, typename IGetCallers, typename ITryInlineCall, typename IDraw>
#define INLINING_PERTURBER inlining_perturber<IGetCallCount, IGetCall, IGetCallers, ITryInlineCall, IDraw>

INLINING_PERTURBER_TEMPLATE
INLINING_PERTURBER::inlining_perturber(IGetCallCount& get_call_count, IGetCall& get_call, IGetCallers& get_callers,
                                       ITryInlineCall& try_inline_call, IDraw& draw, bool shared)
    : get_call_count_(get_call_count)
    , get_call_(get_call)
    , get_callers_(get_callers)
    , try_inline_call_(try_inline_call)
    , draw_(draw)
    , shared_(shared) {}

INLINING_PERTURBER_TEMPLATE
bool INLINING_PERTURBER::perturb_inlining(expression&) {
    const size_t call_count = get_call_count_.get_call_count();
    if (call_count == 0) return false;
    const auto [caller, call_node] = get_call_.get_call(draw_.draw(call_count));
    const node::call& call = std::get<node::call>(caller->nodes.at(call_node).content);
    const bool callee_shared = get_callers_.get_callers(call.definition->expression.get()) > 1;
    if (callee_shared != shared_) return false;
    return try_inline_call_.try_inline_call(*caller, call_node);
}

#undef INLINING_PERTURBER_TEMPLATE
#undef INLINING_PERTURBER

#endif
