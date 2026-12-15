#ifndef SINGLE_CALL_INLINER_HPP
#define SINGLE_CALL_INLINER_HPP

#include <cstddef>
#include <map>
#include <memory>
#include <variant>
#include <vector>
#include "value_objects/expression.hpp"
#include "value_objects/function_definition.hpp"
#include "value_objects/node.hpp"

// Inlines every call to a helper the model calls only there: a helper called once saves nothing and costs its call
// and params. Inlining one may leave another called once, so it repeats until none is. Returns how many it inlined.
template<typename IFindHelpers, typename ITryInlineCall>
struct single_call_inliner {
    single_call_inliner(IFindHelpers& find_helpers, ITryInlineCall& try_inline_call);
    size_t inline_single_calls(expression& model);
private:
    struct call_site {
        expression* caller;
        node_id call_node;
        size_t calls;
    };

    IFindHelpers& find_helpers_;
    ITryInlineCall& try_inline_call_;
};

#define SINGLE_CALL_INLINER_TEMPLATE template<typename IFindHelpers, typename ITryInlineCall>
#define SINGLE_CALL_INLINER single_call_inliner<IFindHelpers, ITryInlineCall>

SINGLE_CALL_INLINER_TEMPLATE
SINGLE_CALL_INLINER::single_call_inliner(IFindHelpers& find_helpers, ITryInlineCall& try_inline_call)
    : find_helpers_(find_helpers)
    , try_inline_call_(try_inline_call) {}

SINGLE_CALL_INLINER_TEMPLATE
size_t SINGLE_CALL_INLINER::inline_single_calls(expression& model) {
    size_t inlined = 0;
    for (bool changed = true; changed;) {
        changed = false;
        std::vector<expression*> callers{&model};
        for (const std::shared_ptr<const function_definition>& helper : find_helpers_.find_helpers(model))
            callers.push_back(helper->expression.get());
        std::map<const function_definition*, call_site> sites;
        for (expression* const caller : callers) {
            for (const auto& [id, inner] : caller->nodes) {
                const node::call* call = std::get_if<node::call>(&inner.content);
                if (call == nullptr || call->definition->expression == nullptr) continue;
                call_site& site = sites.try_emplace(call->definition.get(), call_site{caller, id, 0}).first->second;
                ++site.calls;
            }
        }
        for (const auto& [helper, site] : sites) {
            if (site.calls != 1) continue;
            if (!try_inline_call_.try_inline_call(*site.caller, site.call_node)) continue;
            ++inlined;
            changed = true;
            break;
        }
    }
    return inlined;
}

#undef SINGLE_CALL_INLINER_TEMPLATE
#undef SINGLE_CALL_INLINER

#endif
