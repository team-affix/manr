#include "infrastructure/invocation_registry.hpp"

#include <utility>
#include "debug_assert.hpp"

invocation_registry::invocation_registry()
    : accepted_()
    , scratch_()
    , places_()
    , no_invocations_() {}

std::unique_ptr<invocation, invocation_releaser> invocation_registry::make_invocation(
    std::shared_ptr<const body> callee, std::vector<std::any> arguments) {
    std::unique_ptr<invocation, invocation_releaser> made(new invocation(std::move(callee), std::move(arguments)),
                                                          invocation_releaser{.registry_ = this});
    vec_t& listed = scratch_[made->get_callee().get()];
    places_.emplace(made.get(), place{.scratch = true, .index = listed.size()});
    listed.push_back(made.get());
    return made;
}

const std::vector<invocation*>& invocation_registry::get_body_invocations(const body* callee) const {
    const auto found = accepted_.find(callee);
    return found == accepted_.end() ? no_invocations_ : found->second;
}

const std::vector<invocation*>& invocation_registry::get_scratch_invocations(const body* callee) const {
    const auto found = scratch_.find(callee);
    return found == scratch_.end() ? no_invocations_ : found->second;
}

void invocation_registry::accept_invocation(invocation* accepted) {
    place& found = places_.at(accepted);
    DEBUG_ASSERT(found.scratch);
    remove(scratch_, accepted, found.index);
    vec_t& listed = accepted_[accepted->get_callee().get()];
    found = place{.scratch = false, .index = listed.size()};
    listed.push_back(accepted);
    for (const auto& [node, kept] : accepted->get_records())
        for (const std::unique_ptr<invocation, invocation_releaser>& subcall : kept.subcalls)
            accept_invocation(subcall.get());
}

void invocation_registry::erase_invocation(invocation* released) {
    const auto found = places_.find(released);
    remove(found->second.scratch ? scratch_ : accepted_, released, found->second.index);
    places_.erase(found);
}

void invocation_registry::remove(map_t& from, invocation* removed, size_t index) {
    const auto found = from.find(removed->get_callee().get());
    vec_t& listed = found->second;
    invocation* const last = listed.back();
    listed[index] = last;
    places_.at(last).index = index;
    listed.pop_back();
    if (listed.empty()) from.erase(found);
}
