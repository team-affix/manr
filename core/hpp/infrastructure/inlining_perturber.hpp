#ifndef INLINING_PERTURBER_HPP
#define INLINING_PERTURBER_HPP

#include <utility>
#include <variant>
#include <vector>
#include "value_objects/expression.hpp"
#include "value_objects/node.hpp"
#include "value_objects/node_id.hpp"

// Inlines a call of a helper, chosen at random among every call of a helper in the model and its helpers: the law
// between contexts that undoes an extraction. Returns whether the model changed.
template<typename IFindExpressions, typename ITryInlineCall, typename IDraw>
struct inlining_perturber {
    inlining_perturber(IFindExpressions& find_expressions, ITryInlineCall& try_inline_call, IDraw& draw);
    bool perturb_inlining(expression& model);
private:
    IFindExpressions& find_expressions_;
    ITryInlineCall& try_inline_call_;
    IDraw& draw_;
};

#define INLINING_PERTURBER_TEMPLATE template<typename IFindExpressions, typename ITryInlineCall, typename IDraw>
#define INLINING_PERTURBER inlining_perturber<IFindExpressions, ITryInlineCall, IDraw>

INLINING_PERTURBER_TEMPLATE
INLINING_PERTURBER::inlining_perturber(IFindExpressions& find_expressions, ITryInlineCall& try_inline_call,
                                       IDraw& draw)
    : find_expressions_(find_expressions)
    , try_inline_call_(try_inline_call)
    , draw_(draw) {}

INLINING_PERTURBER_TEMPLATE
bool INLINING_PERTURBER::perturb_inlining(expression& model) {
    std::vector<std::pair<expression*, node_id>> calls;
    for (expression* const searched : find_expressions_.find_expressions(model, {}))
        for (const auto& [id, found] : searched->nodes) {
            const node::call* const call = std::get_if<node::call>(&found.content);
            const bool calls_helper = call != nullptr && call->definition->expression != nullptr;
            if (!calls_helper) continue;
            calls.emplace_back(searched, id);
        }
    if (calls.empty()) return false;
    const std::pair<expression*, node_id> chosen = calls[draw_.draw(calls.size())];
    return try_inline_call_.try_inline_call(*chosen.first, chosen.second);
}

#undef INLINING_PERTURBER_TEMPLATE
#undef INLINING_PERTURBER

#endif
