#include "infrastructure/cycle_detector.hpp"

#include <variant>
#include "value_objects/node.hpp"

bool cycle_detector::detect_cycle(const function_definition& placed, const expression* target) const {
    set_t seen;
    return visit_definition(placed, target, seen);
}

bool cycle_detector::visit_definition(const function_definition& visited, const expression* target,
                                      set_t& seen) const {
    const bool first_visit = seen.insert(&visited).second;
    if (!first_visit || visited.expression == nullptr) return false;
    if (visited.expression.get() == target) return true;
    for (const auto& [id, inner] : visited.expression->nodes) {
        const node::call* call = std::get_if<node::call>(&inner.content);
        const node::reference* reference = std::get_if<node::reference>(&inner.content);
        if (call != nullptr && visit_definition(*call->definition, target, seen)) return true;
        if (reference != nullptr && visit_definition(*reference->definition, target, seen)) return true;
    }
    return false;
}
