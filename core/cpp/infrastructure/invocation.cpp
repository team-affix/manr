#include "infrastructure/invocation.hpp"

#include <utility>
#include "debug_assert.hpp"

invocation::invocation(std::shared_ptr<const body> callee, std::vector<std::any> arguments)
    : callee_(std::move(callee))
    , arguments_(std::move(arguments))
    , site_{.caller = nullptr, .node = 0}
    , records_() {}

const std::shared_ptr<const body>& invocation::get_callee() const {
    return callee_;
}

const std::vector<std::any>& invocation::get_arguments() const {
    return arguments_;
}

const call_site& invocation::get_site() const {
    return site_;
}

record& invocation::get_record(node_id node) {
    return records_.at(node);
}

const std::unordered_map<node_id, record>& invocation::get_records() const {
    return records_;
}

void invocation::place_record(node_id node, record placed) {
    for (const std::unique_ptr<invocation, invocation_releaser>& subcall : placed.subcalls)
        subcall->site_ = call_site{.caller = this, .node = node};
    [[maybe_unused]] const bool inserted = records_.emplace(node, std::move(placed)).second;
    DEBUG_ASSERT(inserted);
}

record invocation::take_record(node_id node) {
    const auto found = records_.find(node);
    DEBUG_ASSERT(found != records_.end());
    record taken = std::move(found->second);
    records_.erase(found);
    for (const std::unique_ptr<invocation, invocation_releaser>& subcall : taken.subcalls)
        subcall->site_ = call_site{.caller = nullptr, .node = 0};
    return taken;
}

void invocation::attach_subcall(node_id node, std::unique_ptr<invocation, invocation_releaser> attached) {
    attached->site_ = call_site{.caller = this, .node = node};
    records_.at(node).subcalls.push_back(std::move(attached));
}
