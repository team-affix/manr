#include "infrastructure/node_output_cache_stack.hpp"

#include "debug_assert.hpp"

node_output_cache_stack::node_output_cache_stack()
    : frames_() {}

void node_output_cache_stack::push_frame(body_id, const std::vector<std::any>&) {
    frames_.emplace_back();
}

void node_output_cache_stack::pop_frame() {
    DEBUG_ASSERT(!frames_.empty());
    frames_.pop_back();
}

const std::any* node_output_cache_stack::find_node_output(const node* e) const {
    DEBUG_ASSERT(!frames_.empty());
    const auto found = frames_.back().find(e);
    return found == frames_.back().end() ? nullptr : &found->second;
}

void node_output_cache_stack::cache_node_output(body_id, const node* e, const std::any& output) {
    DEBUG_ASSERT(!frames_.empty());
    const bool inserted = frames_.back().emplace(e, output).second;
    DEBUG_ASSERT(inserted);
}
