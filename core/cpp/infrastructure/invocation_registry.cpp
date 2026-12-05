#include "infrastructure/invocation_registry.hpp"

#include <utility>
#include "debug_assert.hpp"

invocation_registry::invocation_registry()
    : invocations_()
    , no_invocations_() {}

std::unique_ptr<invocation, invocation_releaser> invocation_registry::make_invocation(context_id context,
                                                                                      std::vector<std::any> arguments) {
    std::unique_ptr<invocation, invocation_releaser> made(
        new invocation{.context = context, .arguments = std::move(arguments), .outputs = {}, .subcalls = {}},
        invocation_releaser{.registry_ = this});
    register_invocation(made.get());
    return made;
}

const std::unordered_set<const invocation*>& invocation_registry::get_context_invocations(context_id context) const {
    const auto found = invocations_.find(context);
    return found == invocations_.end() ? no_invocations_ : found->second;
}

void invocation_registry::register_invocation(const invocation* adopted) {
    const bool inserted = invocations_[adopted->context].insert(adopted).second;
    DEBUG_ASSERT(inserted);
}

void invocation_registry::erase_invocation(const invocation* released) {
    const auto found = invocations_.find(released->context);
    DEBUG_ASSERT(found != invocations_.end());
    const size_t erased = found->second.erase(released);
    DEBUG_ASSERT(erased == 1);
    if (found->second.empty()) invocations_.erase(found);
}
