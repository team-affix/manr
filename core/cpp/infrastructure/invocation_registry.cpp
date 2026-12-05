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
    invocations_[context].insert(made.get());
    return made;
}

const std::unordered_set<const invocation*>& invocation_registry::get_context_invocations(context_id context) const {
    const auto found = invocations_.find(context);
    return found == invocations_.end() ? no_invocations_ : found->second;
}

void invocation_registry::import_invocation(std::unique_ptr<invocation, invocation_releaser>& owned) {
    DEBUG_ASSERT(owned != nullptr);
    owned.get_deleter().registry_->erase_invocation(owned.get());
    const bool inserted = invocations_[owned->context].insert(owned.get()).second;
    DEBUG_ASSERT(inserted);
    owned.get_deleter().registry_ = this;
    for (auto& [at, subcall] : owned->subcalls)
        import_invocation(subcall);
}

void invocation_registry::erase_invocation(const invocation* released) {
    const auto found = invocations_.find(released->context);
    DEBUG_ASSERT(found != invocations_.end());
    const size_t erased = found->second.erase(released);
    DEBUG_ASSERT(erased == 1);
    if (found->second.empty()) invocations_.erase(found);
}
